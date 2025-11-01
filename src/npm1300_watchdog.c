/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (c) 2025 NetSensors Ltd
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * This software uses Nordic Semiconductor's nRF Connect SDK and Circuit Dojo's
 * Feather nRF9151 hardware platform.
 */

#include "npm1300_watchdog.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/device.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(npm1300_watchdog, LOG_LEVEL_DBG);

/* Thread stack size for watchdog feeder thread */
#define NPM1300_WDT_THREAD_STACK_SIZE 1024
#define NPM1300_WDT_THREAD_PRIORITY 5

/* Watchdog module state */
struct npm1300_watchdog_state {
    const struct device *wdt_dev;
    int wdt_channel_id;
    uint32_t timeout_sec;
    uint32_t feed_interval_sec;
    bool auto_feed_enabled;
    bool is_running;
    bool is_initialized;
    struct k_thread feeder_thread;
    k_tid_t feeder_thread_id;
    struct k_sem stop_sem;
    atomic_t feed_request;
};

/* Global watchdog state */
static struct npm1300_watchdog_state wdt_state = {
    .wdt_channel_id = -1,
    .is_initialized = false,
    .is_running = false,
};

/* Thread stack for watchdog feeder */
K_THREAD_STACK_DEFINE(wdt_feeder_stack, NPM1300_WDT_THREAD_STACK_SIZE);

/* Mutex for thread safety */
K_MUTEX_DEFINE(wdt_mutex);

/**
 * @brief Watchdog feeder thread function
 * 
 * This thread runs in the background and automatically feeds the watchdog
 * at the configured interval when auto-feeding is enabled.
 */
static void npm1300_watchdog_feeder_thread(void *arg1, void *arg2, void *arg3)
{
    ARG_UNUSED(arg1);
    ARG_UNUSED(arg2);
    ARG_UNUSED(arg3);

    LOG_INF("NPM1300 watchdog feeder thread started");

    while (true) {
        /* Wait for the feed interval or stop signal */
        if (k_sem_take(&wdt_state.stop_sem, K_SECONDS(wdt_state.feed_interval_sec)) == 0) {
            /* Stop signal received */
            LOG_DBG("Watchdog feeder thread stop signal received");
            break;
        }

        /* Check if we should still be running and auto-feed is enabled */
        k_mutex_lock(&wdt_mutex, K_FOREVER);
        bool should_feed = wdt_state.is_running && wdt_state.auto_feed_enabled;
        k_mutex_unlock(&wdt_mutex);

        if (should_feed) {
            /* Feed the watchdog */
            int ret = wdt_feed(wdt_state.wdt_dev, wdt_state.wdt_channel_id);
            if (ret < 0) {
                LOG_ERR("Auto-feed failed: %d - system may reset!", ret);
            } else {
                LOG_DBG("Watchdog auto-fed successfully");
            }
        }

        /* Check for manual feed requests */
        if (atomic_cas(&wdt_state.feed_request, 1, 0)) {
            if (wdt_state.is_running) {
                int ret = wdt_feed(wdt_state.wdt_dev, wdt_state.wdt_channel_id);
                if (ret < 0) {
                    LOG_ERR("Manual feed failed: %d", ret);
                } else {
                    LOG_DBG("Watchdog manually fed successfully");
                }
            }
        }
    }

    LOG_INF("NPM1300 watchdog feeder thread stopped");
}

int npm1300_watchdog_init(const struct npm1300_watchdog_config *config)
{
    int ret;

    k_mutex_lock(&wdt_mutex, K_FOREVER);

    if (wdt_state.is_initialized) {
        LOG_WRN("NPM1300 watchdog already initialized");
        k_mutex_unlock(&wdt_mutex);
        return -EALREADY;
    }

    /* Use default config if none provided */
    struct npm1300_watchdog_config default_config = {
        .timeout_sec = NPM1300_WATCHDOG_DEFAULT_TIMEOUT_SEC,
        .feed_interval_sec = NPM1300_WATCHDOG_DEFAULT_FEED_INTERVAL_SEC,
        .auto_feed_enable = false,  /* Default to manual feeding for safety */
    };

    if (config == NULL) {
        config = &default_config;
    }

    /* Get NPM1300 watchdog device */
    wdt_state.wdt_dev = DEVICE_DT_GET(DT_NODELABEL(npm1300_wdt));
    if (!device_is_ready(wdt_state.wdt_dev)) {
        LOG_ERR("NPM1300 watchdog device not ready");
        k_mutex_unlock(&wdt_mutex);
        return -ENODEV;
    }

    /* Store configuration */
    wdt_state.timeout_sec = config->timeout_sec;
    wdt_state.feed_interval_sec = config->feed_interval_sec;
    wdt_state.auto_feed_enabled = config->auto_feed_enable;

    /* Initialize semaphore for thread control */
    k_sem_init(&wdt_state.stop_sem, 0, 1);
    atomic_set(&wdt_state.feed_request, 0);

    /* Configure watchdog */
    struct wdt_timeout_cfg wdt_config = {
        .window.min = 0U,
        .window.max = wdt_state.timeout_sec * 1000U,  /* Convert seconds to milliseconds */
        .callback = NULL,
        .flags = WDT_FLAG_RESET_SOC,
    };

    wdt_state.wdt_channel_id = wdt_install_timeout(wdt_state.wdt_dev, &wdt_config);
    if (wdt_state.wdt_channel_id < 0) {
        LOG_ERR("Failed to install watchdog timeout: %d", wdt_state.wdt_channel_id);
        k_mutex_unlock(&wdt_mutex);
        return wdt_state.wdt_channel_id;
    }

    /* Create feeder thread */
    wdt_state.feeder_thread_id = k_thread_create(
        &wdt_state.feeder_thread,
        wdt_feeder_stack,
        K_THREAD_STACK_SIZEOF(wdt_feeder_stack),
        npm1300_watchdog_feeder_thread,
        NULL, NULL, NULL,
        NPM1300_WDT_THREAD_PRIORITY,
        0,
        K_NO_WAIT
    );

    if (wdt_state.feeder_thread_id == NULL) {
        LOG_ERR("Failed to create watchdog feeder thread");
        k_mutex_unlock(&wdt_mutex);
        return -ENOMEM;
    }

    k_thread_name_set(wdt_state.feeder_thread_id, "npm1300_wdt");

    wdt_state.is_initialized = true;

    LOG_INF("NPM1300 watchdog initialized:");
    LOG_INF("  Timeout: %u seconds (%u hours)", wdt_state.timeout_sec, wdt_state.timeout_sec / 3600);
    LOG_INF("  Feed interval: %u seconds (%u hours)", wdt_state.feed_interval_sec, wdt_state.feed_interval_sec / 3600);
    LOG_INF("  Auto-feed: %s", wdt_state.auto_feed_enabled ? "enabled" : "disabled");
    LOG_INF("  Channel ID: %d", wdt_state.wdt_channel_id);

    k_mutex_unlock(&wdt_mutex);
    return 0;
}

int npm1300_watchdog_start(void)
{
    int ret;

    k_mutex_lock(&wdt_mutex, K_FOREVER);

    if (!wdt_state.is_initialized) {
        LOG_ERR("Watchdog not initialized");
        k_mutex_unlock(&wdt_mutex);
        return -EINVAL;
    }

    if (wdt_state.is_running) {
        LOG_WRN("Watchdog already running");
        k_mutex_unlock(&wdt_mutex);
        return -EALREADY;
    }

    /* Start the hardware watchdog */
    ret = wdt_setup(wdt_state.wdt_dev, WDT_OPT_PAUSE_HALTED_BY_DBG);
    if (ret < 0) {
        LOG_ERR("Failed to start watchdog: %d", ret);
        k_mutex_unlock(&wdt_mutex);
        return ret;
    }

    wdt_state.is_running = true;

    LOG_INF("NPM1300 watchdog started - %u second timeout (%u hours)", 
            wdt_state.timeout_sec, wdt_state.timeout_sec / 3600);
    LOG_INF("System will power cycle if not fed within %u seconds", wdt_state.timeout_sec);

    k_mutex_unlock(&wdt_mutex);
    return 0;
}

int npm1300_watchdog_stop(void)
{
    k_mutex_lock(&wdt_mutex, K_FOREVER);

    if (!wdt_state.is_initialized) {
        LOG_ERR("Watchdog not initialized");
        k_mutex_unlock(&wdt_mutex);
        return -EINVAL;
    }

    if (!wdt_state.is_running) {
        LOG_WRN("Watchdog not running");
        k_mutex_unlock(&wdt_mutex);
        return -EALREADY;
    }

    wdt_state.is_running = false;

    /* Signal feeder thread to stop */
    k_sem_give(&wdt_state.stop_sem);

    LOG_INF("NPM1300 watchdog stopped");

    k_mutex_unlock(&wdt_mutex);
    return 0;
}

int npm1300_watchdog_feed(void)
{
    if (!wdt_state.is_initialized) {
        return -EINVAL;
    }

    if (!wdt_state.is_running) {
        return -EINVAL;
    }

    /* Set atomic flag to request feeding from the thread */
    atomic_set(&wdt_state.feed_request, 1);

    return 0;
}

int npm1300_watchdog_set_timeout(uint32_t timeout_sec)
{
    k_mutex_lock(&wdt_mutex, K_FOREVER);

    if (!wdt_state.is_initialized) {
        LOG_ERR("Watchdog not initialized");
        k_mutex_unlock(&wdt_mutex);
        return -EINVAL;
    }

    if (wdt_state.is_running) {
        LOG_ERR("Cannot change timeout while watchdog is running");
        k_mutex_unlock(&wdt_mutex);
        return -EBUSY;
    }

    wdt_state.timeout_sec = timeout_sec;

    /* Update feed interval to half of timeout */
    wdt_state.feed_interval_sec = timeout_sec / 2;

    LOG_INF("Watchdog timeout set to %u seconds (%u hours)", timeout_sec, timeout_sec / 3600);

    k_mutex_unlock(&wdt_mutex);
    return 0;
}

uint32_t npm1300_watchdog_get_timeout(void)
{
    return wdt_state.timeout_sec;
}

void npm1300_watchdog_reset_system(void)
{
    LOG_WRN("Forcing immediate system reset via watchdog");
    
    if (wdt_state.is_initialized && wdt_state.is_running) {
        /* Stop feeding and wait for timeout */
        k_mutex_lock(&wdt_mutex, K_FOREVER);
        wdt_state.auto_feed_enabled = false;
        k_mutex_unlock(&wdt_mutex);
        
        LOG_WRN("Watchdog feeding disabled - system will reset in %u seconds", 
                wdt_state.timeout_sec);
    } else {
        LOG_ERR("Watchdog not running - cannot force reset");
    }

    /* Wait indefinitely - system should reset before this returns */
    while (1) {
        k_sleep(K_MSEC(1000));
    }
}

bool npm1300_watchdog_is_running(void)
{
    return wdt_state.is_running;
}

int npm1300_watchdog_set_auto_feed(bool enable, uint32_t feed_interval_sec)
{
    k_mutex_lock(&wdt_mutex, K_FOREVER);

    if (!wdt_state.is_initialized) {
        LOG_ERR("Watchdog not initialized");
        k_mutex_unlock(&wdt_mutex);
        return -EINVAL;
    }

    wdt_state.auto_feed_enabled = enable;
    
    if (enable && feed_interval_sec > 0) {
        wdt_state.feed_interval_sec = feed_interval_sec;
    }

    LOG_INF("Auto-feed %s, interval: %u seconds (%u hours)", 
            enable ? "enabled" : "disabled", 
            wdt_state.feed_interval_sec,
            wdt_state.feed_interval_sec / 3600);

    k_mutex_unlock(&wdt_mutex);
    return 0;
}