<!--
SPDX-License-Identifier: MIT

Copyright (c) 2025 NetSensors Ltd

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

This software uses Nordic Semiconductor's nRF Connect SDK and Circuit Dojo's
Feather nRF9151 hardware platform.
-->

# NPM1300 Watchdog API Documentation

## Overview

The NPM1300 Watchdog API provides a comprehensive, thread-safe interface to the NPM1300 PMIC's hardware watchdog functionality. This module enables reliable system monitoring with configurable timeouts, automatic or manual feeding, and power-cycle reset capabilities.

## Key Features

- **Hardware Power-Cycle Reset**: Uses NPM1300 PMIC to completely power cycle the system
- **Configurable Timeouts**: Support for timeouts from seconds to days (default: 24 hours)
- **Thread-Safe Operations**: All functions are protected with mutexes for concurrent access
- **Background Worker Thread**: Optional automatic feeding with configurable intervals
- **Manual Control**: Precise control over when the watchdog is fed
- **Runtime Configuration**: Change timeout and feeding behavior at runtime

## Architecture

```
┌─────────────────┐    ┌──────────────────┐    ┌─────────────────┐
│  Application    │    │   NPM1300        │    │   NPM1300       │
│   Thread(s)     │◄──►│  Watchdog API    │◄──►│   Hardware      │
└─────────────────┘    └──────────────────┘    └─────────────────┘
                              │
                              ▼
                       ┌──────────────────┐
                       │   Background     │
                       │  Feeder Thread   │
                       └──────────────────┘
```

## Configuration Structure

### `struct npm1300_watchdog_config`

```c
struct npm1300_watchdog_config {
    uint32_t timeout_sec;        // Watchdog timeout in seconds
    uint32_t feed_interval_sec;  // Auto-feed interval in seconds (0 = manual only)
    bool auto_feed_enable;       // Enable automatic feeding thread
};
```

**Default Values:**
- `timeout_sec`: 86400 (24 hours)
- `feed_interval_sec`: 43200 (12 hours)
- `auto_feed_enable`: false (manual feeding for safety)

## API Functions

### Initialization and Control

#### `npm1300_watchdog_init()`

```c
int npm1300_watchdog_init(const struct npm1300_watchdog_config *config);
```

**Purpose**: Initialize the NPM1300 watchdog module with specified configuration.

**Parameters**:
- `config`: Pointer to configuration structure, or NULL for defaults

**Returns**:
- `0`: Success
- `-EALREADY`: Already initialized
- `-ENODEV`: NPM1300 device not ready
- `-ENOMEM`: Thread creation failed

**Example**:
```c
// Use default configuration (24-hour timeout, manual feeding)
int ret = npm1300_watchdog_init(NULL);

// Custom configuration
struct npm1300_watchdog_config config = {
    .timeout_sec = 3600,        // 1 hour
    .feed_interval_sec = 1800,  // 30 minutes
    .auto_feed_enable = true
};
ret = npm1300_watchdog_init(&config);
```

**Thread Safety**: ✅ Yes

---

#### `npm1300_watchdog_start()`

```c
int npm1300_watchdog_start(void);
```

**Purpose**: Start the hardware watchdog timer and begin countdown.

**Returns**:
- `0`: Success
- `-EINVAL`: Not initialized
- `-EALREADY`: Already running
- Negative: Hardware setup error

**Example**:
```c
ret = npm1300_watchdog_start();
if (ret < 0) {
    LOG_ERR("Failed to start watchdog: %d", ret);
}
```

**Thread Safety**: ✅ Yes

---

#### `npm1300_watchdog_stop()`

```c
int npm1300_watchdog_stop(void);
```

**Purpose**: Stop the watchdog timer and automatic feeding thread.

**Returns**:
- `0`: Success
- `-EINVAL`: Not initialized
- `-EALREADY`: Not running

**Example**:
```c
ret = npm1300_watchdog_stop();
```

**Thread Safety**: ✅ Yes

### Feeding Operations

#### `npm1300_watchdog_feed()`

```c
int npm1300_watchdog_feed(void);
```

**Purpose**: Feed the watchdog to reset the timeout counter. This is the primary function to prevent system reset.

**Returns**:
- `0`: Success (feed request queued)
- `-EINVAL`: Not initialized or not running

**Example**:
```c
// Feed after successful operation
if (critical_operation_success()) {
    ret = npm1300_watchdog_feed();
    if (ret == 0) {
        LOG_INF("System health confirmed");
    }
}
```

**Thread Safety**: ✅ Yes (uses atomic operations)

**Note**: This function queues a feed request that is processed by the background thread.

### Configuration Management

#### `npm1300_watchdog_set_timeout()`

```c
int npm1300_watchdog_set_timeout(uint32_t timeout_sec);
```

**Purpose**: Change the watchdog timeout value. Watchdog must be stopped first.

**Parameters**:
- `timeout_sec`: New timeout in seconds

**Returns**:
- `0`: Success
- `-EINVAL`: Not initialized
- `-EBUSY`: Watchdog currently running

**Example**:
```c
// Stop watchdog, change timeout, restart
npm1300_watchdog_stop();
ret = npm1300_watchdog_set_timeout(7200);  // 2 hours
npm1300_watchdog_start();
```

**Thread Safety**: ✅ Yes

---

#### `npm1300_watchdog_get_timeout()`

```c
uint32_t npm1300_watchdog_get_timeout(void);
```

**Purpose**: Get the current timeout value.

**Returns**: Current timeout in seconds, or 0 if not initialized

**Example**:
```c
uint32_t timeout = npm1300_watchdog_get_timeout();
LOG_INF("Current timeout: %u seconds (%u hours)", timeout, timeout / 3600);
```

**Thread Safety**: ✅ Yes

---

#### `npm1300_watchdog_set_auto_feed()`

```c
int npm1300_watchdog_set_auto_feed(bool enable, uint32_t feed_interval_sec);
```

**Purpose**: Enable or disable automatic feeding with specified interval.

**Parameters**:
- `enable`: true to enable, false to disable
- `feed_interval_sec`: Feed interval in seconds (ignored if enable is false)

**Returns**:
- `0`: Success
- `-EINVAL`: Not initialized

**Example**:
```c
// Enable auto-feeding every 30 minutes
ret = npm1300_watchdog_set_auto_feed(true, 1800);

// Disable auto-feeding for manual control
ret = npm1300_watchdog_set_auto_feed(false, 0);
```

**Thread Safety**: ✅ Yes

### Status and Control

#### `npm1300_watchdog_is_running()`

```c
bool npm1300_watchdog_is_running(void);
```

**Purpose**: Check if the watchdog is currently active.

**Returns**: true if running, false otherwise

**Example**:
```c
if (npm1300_watchdog_is_running()) {
    LOG_INF("Watchdog is active");
    npm1300_watchdog_feed();
}
```

**Thread Safety**: ✅ Yes

---

#### `npm1300_watchdog_reset_system()`

```c
void npm1300_watchdog_reset_system(void);
```

**Purpose**: Force an immediate system reset by disabling feeding and waiting for timeout.

**Returns**: This function does not return (system resets)

**Example**:
```c
// Emergency reset
if (critical_error_detected()) {
    LOG_ERR("Critical error - forcing system reset");
    npm1300_watchdog_reset_system();
    // System will reset, this line never executes
}
```

**Thread Safety**: ✅ Yes

**Warning**: This function will cause a system reset. Use only for emergency recovery.

## Usage Patterns

### Pattern 1: Manual Feeding with Health Checks

```c
int main(void) {
    // Initialize with manual feeding
    struct npm1300_watchdog_config config = {
        .timeout_sec = 300,         // 5 minutes
        .auto_feed_enable = false   // Manual control
    };
    
    npm1300_watchdog_init(&config);
    npm1300_watchdog_start();
    
    while (1) {
        // Perform critical operations
        bool system_healthy = check_sensors() && 
                              check_communication() && 
                              check_memory();
        
        // Only feed if system is healthy
        if (system_healthy) {
            npm1300_watchdog_feed();
            LOG_INF("System healthy - watchdog fed");
        } else {
            LOG_WRN("System unhealthy - watchdog NOT fed");
            // System will reset in 5 minutes if not recovered
        }
        
        k_sleep(K_SECONDS(60));  // Check every minute
    }
}
```

### Pattern 2: Auto-Feeding with Manual Override

```c
int main(void) {
    // Initialize with auto-feeding
    struct npm1300_watchdog_config config = {
        .timeout_sec = 3600,        // 1 hour
        .feed_interval_sec = 1800,  // 30 minutes
        .auto_feed_enable = true    // Background protection
    };
    
    npm1300_watchdog_init(&config);
    npm1300_watchdog_start();
    
    while (1) {
        // Normal operations with background protection
        perform_regular_tasks();
        
        // Override auto-feeding if needed
        if (critical_error_detected()) {
            npm1300_watchdog_set_auto_feed(false, 0);
            LOG_ERR("Critical error - disabled auto-feed, system will reset");
        }
        
        k_sleep(K_SECONDS(10));
    }
}
```

### Pattern 3: Dynamic Timeout Adjustment

```c
void enter_critical_mode(void) {
    // Stop watchdog, reduce timeout for critical operations
    npm1300_watchdog_stop();
    npm1300_watchdog_set_timeout(120);  // 2 minutes
    npm1300_watchdog_start();
    
    LOG_INF("Entered critical mode - 2 minute watchdog timeout");
}

void exit_critical_mode(void) {
    // Return to normal timeout
    npm1300_watchdog_stop();
    npm1300_watchdog_set_timeout(3600);  // 1 hour
    npm1300_watchdog_start();
    
    LOG_INF("Exited critical mode - 1 hour watchdog timeout");
}
```

## Configuration Options

### Build-Time Configuration

In `prj.conf`:
```properties
# Override default 24-hour timeout
CONFIG_NPM1300_WATCHDOG_TIMEOUT_SEC=7200  # 2 hours

# Required for threading support
CONFIG_MULTITHREADING=y
CONFIG_WATCHDOG=y
```

### Device Tree Configuration

In your `.overlay` file:
```dts
&i2c2 {
    npm1300_pmic: pmic@6b {
        compatible = "nordic,npm1300";
        reg = <0x6b>;
        
        npm1300_wdt: npm1300_wdt {
            compatible = "nordic,npm1300-wdt";
            status = "okay";
        };
    };
};
```

## Error Handling

### Common Error Codes

| Error Code | Meaning | Resolution |
|------------|---------|------------|
| `-EINVAL` | Invalid parameter or state | Check initialization and parameters |
| `-ENODEV` | NPM1300 device not ready | Verify device tree and hardware |
| `-EALREADY` | Operation already done | Check current state before calling |
| `-EBUSY` | Operation not allowed in current state | Stop watchdog before changing config |
| `-ENOMEM` | Memory allocation failed | Check system memory and stack sizes |

### Error Handling Example

```c
int ret = npm1300_watchdog_init(&config);
switch (ret) {
    case 0:
        LOG_INF("Watchdog initialized successfully");
        break;
    case -EALREADY:
        LOG_WRN("Watchdog already initialized");
        break;
    case -ENODEV:
        LOG_ERR("NPM1300 device not available");
        // Continue without watchdog protection
        break;
    case -ENOMEM:
        LOG_ERR("Failed to create watchdog thread");
        // System may need more memory/stack
        break;
    default:
        LOG_ERR("Unknown error: %d", ret);
        break;
}
```

## Thread Safety Details

### Synchronization Mechanisms

- **Mutex Protection**: All configuration changes are protected by `wdt_mutex`
- **Atomic Operations**: Feed requests use atomic variables for lockless operation
- **Semaphore Signaling**: Thread stop/start uses semaphores for clean shutdown

### Thread Priority

The watchdog feeder thread runs at priority 5 with a 1KB stack, ensuring reliable operation without interfering with application threads.

## Performance Considerations

### Memory Usage

- **Static Memory**: ~200 bytes for state structure
- **Thread Stack**: 1KB for feeder thread
- **Code Size**: ~4KB flash memory

### CPU Usage

- **Background Thread**: Wakes only at feed intervals (very low CPU usage)
- **Feed Operations**: Minimal overhead (atomic flag set + hardware I2C transaction)
- **Mutex Operations**: Brief locking periods for configuration changes

## Best Practices

### 1. Choose Appropriate Timeouts

```c
// Too short - may cause false resets
.timeout_sec = 30;

// Good for critical systems
.timeout_sec = 300;  // 5 minutes

// Good for long-running operations
.timeout_sec = 3600; // 1 hour

// Good for development/debugging
.timeout_sec = 86400; // 24 hours
```

### 2. Use Manual Feeding for Critical Systems

```c
// Preferred for safety-critical applications
.auto_feed_enable = false;  // Requires explicit health confirmation
```

### 3. Implement Proper Health Checks

```c
bool system_healthy(void) {
    return sensor_check() && 
           communication_check() && 
           memory_check() && 
           application_logic_check();
}

// Only feed if truly healthy
if (system_healthy()) {
    npm1300_watchdog_feed();
}
```

### 4. Log Watchdog Operations

```c
// Enable debug logging for watchdog module
LOG_MODULE_REGISTER(npm1300_watchdog, LOG_LEVEL_DBG);
```

### 5. Test Reset Functionality

```c
// Periodically test that reset actually works
#ifdef CONFIG_WATCHDOG_TEST_MODE
    if (test_reset_needed()) {
        LOG_WRN("Testing watchdog reset functionality");
        npm1300_watchdog_reset_system();
    }
#endif
```

## Integration Examples

### With nRF Connect SDK Applications

```c
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "npm1300_watchdog.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

int main(void) {
    // Initialize watchdog with reasonable defaults
    struct npm1300_watchdog_config wdt_config = {
        .timeout_sec = 1800,        // 30 minutes
        .feed_interval_sec = 900,   // 15 minutes
        .auto_feed_enable = false   // Manual for safety
    };
    
    int ret = npm1300_watchdog_init(&wdt_config);
    if (ret == 0) {
        npm1300_watchdog_start();
        LOG_INF("Watchdog protection enabled");
    }
    
    // Your application main loop
    application_main_loop();
    
    return 0;
}
```

This comprehensive documentation covers all aspects of the NPM1300 Watchdog API, from basic usage to advanced patterns and best practices.