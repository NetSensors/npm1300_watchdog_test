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

#ifndef NPM1300_WATCHDOG_H
#define NPM1300_WATCHDOG_H

#include <zephyr/kernel.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file npm1300_watchdog.h
 * @brief NPM1300 PMIC Watchdog Driver
 * @version 1.0
 * @date 2025-11-01
 * 
 * @section Description
 * This module provides a comprehensive, thread-safe interface to the NPM1300 PMIC's
 * hardware watchdog functionality. It enables reliable system monitoring with:
 * 
 * - Configurable timeouts (seconds to days, default: 24 hours)
 * - Thread-safe operations with mutex protection
 * - Background worker thread for automatic feeding
 * - Manual control for safety-critical applications
 * - Hardware power-cycle reset (more reliable than software reset)
 * 
 * @section Usage
 * Basic usage:
 * @code
 * #include "npm1300_watchdog.h"
 * 
 * // Initialize with defaults (24-hour timeout, manual feeding)
 * npm1300_watchdog_init(NULL);
 * npm1300_watchdog_start();
 * 
 * // In main loop - feed only if system is healthy
 * if (system_is_healthy()) {
 *     npm1300_watchdog_feed();
 * }
 * @endcode
 * 
 * @section Thread_Safety
 * All functions are thread-safe and can be called from any context:
 * - Configuration changes use mutex protection
 * - Feed operations use atomic variables
 * - Background thread handles hardware communication
 * 
 * @section Power_Cycle_Reset
 * When the watchdog times out, the NPM1300 PMIC:
 * 1. Cuts power to all voltage rails (BUCK1, BUCK2, LDO1, LDO2)
 * 2. Waits for capacitor discharge
 * 3. Restores power in proper sequence
 * 4. Releases nRF9151 from reset
 * 5. System boots fresh from power-on reset
 * 
 * This provides more reliable recovery than software-only resets.
 * 
 * @warning The default timeout is 24 hours. Ensure your application feeds
 *          the watchdog regularly or the system will reset!
 * 
 * @author Nordic Semiconductor / Circuit Dojo
 * @copyright Copyright (c) 2025
 */

/** Default watchdog timeout in seconds (24 hours) */
#ifndef CONFIG_NPM1300_WATCHDOG_TIMEOUT_SEC
#define NPM1300_WATCHDOG_DEFAULT_TIMEOUT_SEC (24 * 60 * 60)  /* 24 hours = 86400 seconds */
#else
#define NPM1300_WATCHDOG_DEFAULT_TIMEOUT_SEC CONFIG_NPM1300_WATCHDOG_TIMEOUT_SEC
#endif

/** Default watchdog feed interval (half of timeout for safety margin) */
#define NPM1300_WATCHDOG_DEFAULT_FEED_INTERVAL_SEC (NPM1300_WATCHDOG_DEFAULT_TIMEOUT_SEC / 2)

/**
 * @brief NPM1300 Watchdog configuration structure
 */
struct npm1300_watchdog_config {
    /** Watchdog timeout in seconds */
    uint32_t timeout_sec;
    /** Feed interval in seconds (0 = manual feeding only) */
    uint32_t feed_interval_sec;
    /** Enable automatic feeding thread */
    bool auto_feed_enable;
};

/**
 * @brief Initialize NPM1300 watchdog module
 * 
 * This function initializes the NPM1300 watchdog with the specified configuration.
 * It sets up the hardware watchdog timer and creates a background thread for
 * feeding operations.
 * 
 * @details
 * - Validates NPM1300 device availability
 * - Configures hardware watchdog timeout
 * - Creates background feeder thread
 * - Sets up synchronization primitives
 * 
 * Default configuration (if config is NULL):
 * - timeout_sec: 86400 (24 hours)
 * - feed_interval_sec: 43200 (12 hours)
 * - auto_feed_enable: false (manual feeding for safety)
 * 
 * @param config Pointer to watchdog configuration structure.
 *               Pass NULL to use safe defaults.
 * 
 * @return 0 on success
 * @return -EALREADY if already initialized
 * @return -ENODEV if NPM1300 device not ready
 * @return -ENOMEM if thread creation failed
 * 
 * @note This function must be called before any other watchdog operations.
 * @note The function creates a background thread that consumes ~1KB stack.
 * 
 * @code
 * // Use safe defaults
 * int ret = npm1300_watchdog_init(NULL);
 * 
 * // Custom configuration
 * struct npm1300_watchdog_config config = {
 *     .timeout_sec = 3600,        // 1 hour
 *     .feed_interval_sec = 1800,  // 30 minutes
 *     .auto_feed_enable = true    // Enable auto-feed
 * };
 * ret = npm1300_watchdog_init(&config);
 * @endcode
 */
int npm1300_watchdog_init(const struct npm1300_watchdog_config *config);

/**
 * @brief Start the NPM1300 watchdog timer
 * 
 * Starts the watchdog countdown. After this call, the watchdog must be
 * fed within the configured timeout period or the system will power cycle.
 * 
 * @return 0 on success, negative error code on failure
 */
int npm1300_watchdog_start(void);

/**
 * @brief Stop the NPM1300 watchdog timer
 * 
 * Stops the watchdog timer and automatic feeding thread if running.
 * 
 * @return 0 on success, negative error code on failure
 */
int npm1300_watchdog_stop(void);

/**
 * @brief Feed the NPM1300 watchdog (reset timer)
 * 
 * Resets the watchdog timer back to the configured timeout value, preventing
 * system reset. This is the primary function to call when confirming system health.
 * 
 * @details
 * This function uses atomic operations to queue a feed request that is processed
 * by the background thread. It does not directly communicate with hardware,
 * making it very fast and safe to call from any context including ISRs.
 * 
 * The actual hardware feeding happens asynchronously in the background thread,
 * typically within milliseconds of this call.
 * 
 * @return 0 on success (feed request queued)
 * @return -EINVAL if watchdog not initialized or not running
 * 
 * @note This function is thread-safe and can be called from any context
 * @note The feed is processed asynchronously by the background thread
 * @note Only call this function when you have confirmed system health
 * 
 * @warning Do not call this function automatically without proper health checks.
 *          The purpose of a watchdog is to reset the system when it's unhealthy.
 * 
 * @code
 * // Good practice - only feed if system is healthy
 * if (sensors_ok() && communication_ok() && memory_ok()) {
 *     npm1300_watchdog_feed();
 *     LOG_INF("System healthy - watchdog fed");
 * } else {
 *     LOG_WRN("System unhealthy - watchdog NOT fed");
 *     // System will reset after timeout if not recovered
 * }
 * @endcode
 */
int npm1300_watchdog_feed(void);

/**
 * @brief Set watchdog timeout value
 * 
 * Changes the watchdog timeout value. The watchdog must be stopped
 * before calling this function.
 * 
 * @param timeout_sec New timeout value in seconds
 * @return 0 on success, negative error code on failure
 */
int npm1300_watchdog_set_timeout(uint32_t timeout_sec);

/**
 * @brief Get current watchdog timeout value
 * 
 * @return Current timeout value in seconds, or 0 if not initialized
 */
uint32_t npm1300_watchdog_get_timeout(void);

/**
 * @brief Trigger immediate watchdog reset
 * 
 * Forces an immediate system reset by disabling watchdog feeding and waiting
 * for the timeout to expire. This provides a clean way to reset the system
 * using the NPM1300's power-cycle mechanism.
 * 
 * @details
 * This function:
 * 1. Disables automatic feeding
 * 2. Logs the reset request
 * 3. Enters an infinite loop waiting for watchdog timeout
 * 4. NPM1300 will power-cycle the system after the timeout period
 * 
 * The reset will occur after the current timeout period (could be seconds to hours
 * depending on configuration). For immediate reset, consider using a short timeout
 * before calling this function.
 * 
 * @warning This function WILL cause a system reset and does not return.
 * @warning Use only for emergency recovery or controlled restart scenarios.
 * @warning Ensure critical data is saved before calling this function.
 * 
 * @note The actual reset time depends on the current watchdog timeout setting
 * @note System will perform a complete power-cycle reset, not just CPU reset
 * @note All volatile data will be lost
 * 
 * @code
 * // Emergency reset on critical error
 * if (unrecoverable_error_detected()) {
 *     LOG_ERR("Critical error detected - forcing system reset");
 *     save_critical_data_to_flash();
 *     npm1300_watchdog_reset_system();
 *     // This line will never execute
 * }
 * 
 * // Controlled restart with short timeout
 * npm1300_watchdog_stop();
 * npm1300_watchdog_set_timeout(10);  // 10 second reset
 * npm1300_watchdog_start();
 * npm1300_watchdog_reset_system();   // Reset in 10 seconds
 * @endcode
 */
void npm1300_watchdog_reset_system(void);

/**
 * @brief Check if watchdog is running
 * 
 * @return true if watchdog is active, false otherwise
 */
bool npm1300_watchdog_is_running(void);

/**
 * @brief Enable/disable automatic feeding
 * 
 * Enables or disables the automatic feeding thread.
 * 
 * @param enable true to enable automatic feeding, false to disable
 * @param feed_interval_sec Feed interval in seconds (ignored if enable is false)
 * @return 0 on success, negative error code on failure
 */
int npm1300_watchdog_set_auto_feed(bool enable, uint32_t feed_interval_sec);

#ifdef __cplusplus
}
#endif

#endif /* NPM1300_WATCHDOG_H */