cmake_minimum_required(VERSION 3.20)

project(p2c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(ARCH_FLAGS
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
)
set(COMPILE_FLAGS
    -Og
    -g3
)
set(COMMON_FLAGS
    --specs=nano.specs
    --specs=nosys.specs
)

# libopencm3
set(OPENCM3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libopencm3")
set(OPENCM3_TARGETS "stm32/f4")
set(OPENCM3_FAMILY "STM32F4")
set(OPENCM3_DEVICE "STM32F411CEU6")
include(cmake/libopencm3.cmake)

# FreeRTOS
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE include)
target_compile_options(freertos_config INTERFACE
    ${ARCH_FLAGS}
    ${COMPILE_FLAGS}
    ${COMMON_FLAGS}
)
set(FREERTOS_HEAP "4")
set(FREERTOS_PORT "GCC_ARM_CM4F")
add_subdirectory(FreeRTOS-Kernel)

# libdevic
add_subdirectory(libdevic)
add_subdirectory(libdevic/port/stm32f4-freertos)

# p2c executable
add_executable(p2c
    src/main.c
    src/rtos.c
    src/run_time_stats.c
    "${OPENCM3_DIR}/tests/shared/trace.c"
    "${OPENCM3_DIR}/tests/shared/trace_stdio.c"
)
target_include_directories(p2c PRIVATE include)
target_link_libraries(p2c PRIVATE
    libopencm3
    freertos_kernel
    libdevic_port_stm32f4_freertos
    libdevic_ydp420
)
target_compile_options(p2c PRIVATE
    ${ARCH_FLAGS}
    ${COMPILE_FLAGS}
    ${COMMON_FLAGS}
    -Wall
)
target_link_options(p2c PRIVATE
    ${ARCH_FLAGS}
    ${COMMON_FLAGS}
    -nostartfiles
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/$<TARGET_FILE_BASE_NAME:p2c>.map,--print-memory-usage"
    -Wl,--gc-sections
)
set_target_properties(p2c PROPERTIES SUFFIX .elf)

# Flash command
add_custom_target(p2c_flash
    COMMAND openocd -f "${CMAKE_CURRENT_SOURCE_DIR}/openocd.cfg" -c "program $<TARGET_FILE:p2c> verify reset exit"
)
