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

# NPM1300 Watchdog API - Quick Reference

## Header Include
```c
#include "npm1300_watchdog.h"
```

## Quick Start

### Minimal Setup (24-hour default)
```c
npm1300_watchdog_init(NULL);  // Use defaults
npm1300_watchdog_start();     // Start watchdog
```

### Custom Setup
```c
struct npm1300_watchdog_config config = {
    .timeout_sec = 3600,        // 1 hour
    .feed_interval_sec = 1800,  // 30 minutes  
    .auto_feed_enable = false   // Manual feeding
};
npm1300_watchdog_init(&config);
npm1300_watchdog_start();
```

## Function Summary

| Function | Purpose | Thread Safe |
|----------|---------|-------------|
| `npm1300_watchdog_init(config)` | Initialize module | ✅ |
| `npm1300_watchdog_start()` | Start watchdog timer | ✅ |
| `npm1300_watchdog_stop()` | Stop watchdog timer | ✅ |
| `npm1300_watchdog_feed()` | Feed watchdog (prevent reset) | ✅ |
| `npm1300_watchdog_set_timeout(sec)` | Change timeout (must stop first) | ✅ |
| `npm1300_watchdog_get_timeout()` | Get current timeout | ✅ |
| `npm1300_watchdog_is_running()` | Check if active | ✅ |
| `npm1300_watchdog_set_auto_feed(enable, interval)` | Enable/disable auto-feed | ✅ |
| `npm1300_watchdog_reset_system()` | Force immediate reset | ✅ |

## Common Patterns

### Manual Feeding (Recommended for Safety)
```c
while (1) {
    if (system_is_healthy()) {
        npm1300_watchdog_feed();  // Only feed if healthy
    }
    k_sleep(K_SECONDS(60));
}
```

### Auto-Feeding (Background Protection)
```c
struct npm1300_watchdog_config config = {
    .timeout_sec = 3600,
    .feed_interval_sec = 1800,
    .auto_feed_enable = true    // Enable auto-feed
};
```

### Emergency Reset
```c
if (critical_error()) {
    npm1300_watchdog_reset_system();  // Force reset
    // This line never executes
}
```

## Configuration

### Default Values
- **Timeout**: 86400 seconds (24 hours)
- **Feed Interval**: 43200 seconds (12 hours)  
- **Auto-Feed**: false (manual feeding)

### Build Configuration (prj.conf)
```properties
CONFIG_WATCHDOG=y
CONFIG_MULTITHREADING=y
# CONFIG_NPM1300_WATCHDOG_TIMEOUT_SEC=7200  # Override default
```

### Device Tree (.overlay)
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

## Error Codes

| Code | Meaning | Solution |
|------|---------|----------|
| `0` | Success | - |
| `-EINVAL` | Invalid parameter/state | Check parameters |
| `-ENODEV` | Device not ready | Check hardware/DT |
| `-EALREADY` | Already done | Check current state |
| `-EBUSY` | Can't change while running | Stop first |
| `-ENOMEM` | Thread creation failed | Check memory |

## Time Conversion Reference

| Seconds | Minutes | Hours | Days | Use Case |
|---------|---------|-------|------|----------|
| 30 | 0.5 | - | - | Testing |
| 300 | 5 | - | - | Critical systems |
| 1800 | 30 | 0.5 | - | Normal operations |
| 3600 | 60 | 1 | - | Long operations |
| 86400 | 1440 | 24 | 1 | Development/debug |

## Best Practices

✅ **DO:**
- Use manual feeding for critical systems
- Implement proper health checks before feeding
- Test reset functionality periodically
- Use appropriate timeouts for your use case
- Enable logging for debugging

❌ **DON'T:**
- Use very short timeouts (< 30 seconds) in production
- Feed the watchdog without verifying system health
- Change timeout while watchdog is running
- Rely on auto-feed for safety-critical applications
- Ignore error return codes

## Example Applications

### Safety System
```c
// Short timeout, manual feeding only
.timeout_sec = 300,        // 5 minutes
.auto_feed_enable = false  // Manual control
```

### IoT Device  
```c
// Long timeout, auto-feed with manual override
.timeout_sec = 3600,       // 1 hour
.feed_interval_sec = 1800, // 30 minutes
.auto_feed_enable = true   // Background protection
```

### Development/Debug
```c
// Very long timeout to avoid interruption
.timeout_sec = 86400,      // 24 hours
.auto_feed_enable = false  // Manual control
```

## Complete Example

```c
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "npm1300_watchdog.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

int main(void) {
    // Custom configuration
    struct npm1300_watchdog_config config = {
        .timeout_sec = 1800,        // 30 minutes
        .feed_interval_sec = 900,   // 15 minutes
        .auto_feed_enable = false   // Manual feeding
    };
    
    // Initialize and start
    int ret = npm1300_watchdog_init(&config);
    if (ret == 0) {
        ret = npm1300_watchdog_start();
        LOG_INF("Watchdog started: %d sec timeout", 
                npm1300_watchdog_get_timeout());
    }
    
    // Main loop
    while (1) {
        // Your application code here
        bool healthy = perform_system_checks();
        
        // Feed only if healthy
        if (healthy && npm1300_watchdog_is_running()) {
            npm1300_watchdog_feed();
            LOG_DBG("System healthy - watchdog fed");
        }
        
        k_sleep(K_SECONDS(60));  // Check every minute
    }
    
    return 0;
}
```