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

/**
 * @file main.c
 * @brief NPM1300 Watchdog Test Application
 * 
 * This application demonstrates the NPM1300 Watchdog API with various
 * configuration and usage patterns.
 * 
 * @section Features
 * - Configurable timeout and feeding intervals
 * - Manual feeding with health checks
 * - Auto-feeding capability
 * - Emergency reset functionality
 * - Comprehensive error handling
 * 
 * @section Usage
 * The application initializes the watchdog with custom settings and
 * demonstrates manual feeding. To test the reset functionality,
 * comment out the feeding code and observe system reset after timeout.
 * 
 * @author Circuit Dojo / Nordic Semiconductor
 * @date 2025-11-01
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "npm1300_watchdog.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_DBG);

/**
 * @brief Simulate system health checks
 * 
 * In a real application, this would check:
 * - Sensor readings are within normal ranges
 * - Communication links are active
 * - Memory usage is acceptable
 * - Application logic is functioning correctly
 * 
 * @return true if system is healthy, false otherwise
 */
static bool system_health_check(void)
{
    /* Placeholder for actual health checks */
    static int health_counter = 0;
    
    /* Simulate occasional unhealthy state for demonstration */
    health_counter++;
    if (health_counter > 10) {
        health_counter = 0;
        LOG_WRN("Simulated unhealthy state - skipping watchdog feed");
        return false;  /* Simulate unhealthy state */
    }
    
    /* In real application, implement actual checks here:
     * - Check sensor values: if (sensor_read() > THRESHOLD) return false;
     * - Check communication: if (!communication_active()) return false;
     * - Check memory: if (heap_usage() > 90%) return false;
     * - Check application state: if (error_count > MAX_ERRORS) return false;
     */
    
    return true;  /* System is healthy */
}

int main(void)
{
    int ret;

    LOG_INF("=== NPM1300 Watchdog Test Application ===");
    LOG_INF("This demo shows watchdog configuration and feeding patterns");

    /* Configure watchdog with test settings for demonstration */
    struct npm1300_watchdog_config wdt_config = {
        .timeout_sec = 20,          /* Short timeout for testing (20 seconds) */
        .feed_interval_sec = 10,    /* Auto-feed every 10 seconds (if enabled) */
        .auto_feed_enable = false,  /* Manual feeding for demonstration */
    };

    LOG_INF("Configuring watchdog with %d second timeout", wdt_config.timeout_sec);

    /* 
     * Initialize with custom config vs defaults:
     * - Use &wdt_config for custom settings
     * - Use NULL for defaults (24-hour timeout, manual feeding)
     */
    ret = npm1300_watchdog_init(&wdt_config);  /* Use custom config for demo */
    if (ret < 0) {
        LOG_ERR("Failed to initialize NPM1300 watchdog: %d", ret);
        LOG_WRN("Continuing without watchdog protection");
    } else {
        LOG_INF("Watchdog initialized successfully");
        
        /* Start the watchdog timer */
        ret = npm1300_watchdog_start();
        if (ret < 0) {
            LOG_ERR("Failed to start NPM1300 watchdog: %d", ret);
        } else {
            LOG_INF("Watchdog started - timeout: %d seconds", 
                    npm1300_watchdog_get_timeout());
        }
    }

    /* Main application loop - demonstrates proper watchdog feeding */
    int loop_count = 0;
    while (1) {
        loop_count++;
        LOG_INF("=== Application Loop %d ===", loop_count);
        
        /* 
         * CRITICAL: Only feed the watchdog if system is healthy
         * This is the core principle of watchdog usage - don't feed
         * unless you've verified the system is working correctly.
         */
        if (npm1300_watchdog_is_running()) {
            bool is_healthy = system_health_check();
            
            if (is_healthy) {
                ret = npm1300_watchdog_feed();
                if (ret < 0) {
                    LOG_ERR("Watchdog feed failed: %d", ret);
                } else {
                    LOG_INF("✅ System healthy - watchdog fed successfully");
                }
            } else {
                LOG_WRN("❌ System unhealthy - watchdog NOT fed");
                LOG_WRN("System will reset in %d seconds if not recovered", 
                        npm1300_watchdog_get_timeout());
                /* 
                 * In this state, the system will reset after the timeout
                 * unless system health is restored and feeding resumes.
                 * This is the desired behavior for fault recovery.
                 */
            }
        } else {
            LOG_WRN("Watchdog not running");
        }
        
        /* 
         * Demonstration of other API functions:
         * Uncomment these sections to test different scenarios
         */
        
        /* Example: Enable auto-feeding after some loops
        if (loop_count == 5) {
            LOG_INF("Enabling auto-feed for background protection");
            npm1300_watchdog_set_auto_feed(true, 10);  // Auto-feed every 10 seconds
        }
        */
        
        /* Example: Force system reset on command
        if (loop_count == 15) {
            LOG_WRN("Demonstrating forced system reset");
            npm1300_watchdog_reset_system();  // This will not return
        }
        */
        
        /* Example: Change timeout dynamically
        if (loop_count == 8) {
            LOG_INF("Changing watchdog timeout to 30 seconds");
            npm1300_watchdog_stop();
            npm1300_watchdog_set_timeout(30);
            npm1300_watchdog_start();
        }
        */

        /*
         * Sleep interval should be shorter than watchdog timeout
         * Current: 5 second sleep with 20 second timeout = safe
         * 
         * For production systems:
         * - Use appropriate sleep intervals for your application
         * - Consider using events/semaphores instead of fixed delays
         * - Implement proper error handling and recovery mechanisms
         */
        LOG_INF("Sleeping 5 seconds before next health check...");
        k_sleep(K_SECONDS(5));
    }

    return 0;
}
