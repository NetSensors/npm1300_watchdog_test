#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(npm1300_watchdog_test)
zephyr_compile_definitions(PROJECT_NAME=${PROJECT_NAME})

# Parse VERSION file and add as compile definitions
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/VERSION)
    file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/VERSION VERSION_FILE_CONTENTS)
    foreach(line ${VERSION_FILE_CONTENTS})
        if(line MATCHES "^([A-Z_]+)[ ]*=[ ]*(.+)$")
            set(var_name ${CMAKE_MATCH_1})
            set(var_value ${CMAKE_MATCH_2})
            # Remove quotes if present
            string(REGEX REPLACE "^\"(.*)\"$" "\\1" var_value "${var_value}")
            # Add as compile definition
            zephyr_compile_definitions(${var_name}=${var_value})
            message(STATUS "VERSION: ${var_name} = ${var_value}")
        endif()
    endforeach()
endif()

# NORDIC SDK APP START
target_sources(app PRIVATE 
    src/main.c
    src/npm1300_watchdog.c
)

# NORDIC SDK APP END

zephyr_include_directories(src)
