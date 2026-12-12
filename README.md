# P2C

STM32F411CEU6: 512KB flash, 128KB SRAM

SWO: PB3

[About Cortex-M4 interrupt priorities in FreeRTOS](https://www.freertos.org/Documentation/02-Kernel/03-Supported-devices/04-Demos/ARM-Cortex/RTOS-Cortex-M3-M4)

## Reflective LCD
The panel is a 4.2" unmarked reflective LCD, no info from the seller, but matches the [Osptek YDP420H005-V3](https://github.com/osptek/display-rlcd-4.2inch-300x400/blob/main/versions/YDP420H005-V3/README_EN.md) Black/White/Red.

The ST7306 controller supports 720 columns and 480 rows, addressed in memory as 60 column addresses (x12bit) and 240 page addresses (x2bit).
This panel uses sources 60 to 659, and gates 0 to 399.

The controller has a peculiar RAM to pixel mapping, with each RAM cell storing 24bits (3bytes for 12pixels in a 6x2 grid).

Bit mapping:
```
       |Pixel 1|Pixel 2|
Line 1 | 1 | 3 | 5 | 7 |
Line 2 | 2 | 4 | 6 | 8 |
```

Color mapping:
|Bit pair|Color|
|-|-|
|00|Off (reddish white)|
|01|Cyan (or a more crisp white)|
|10|Red|
|11|Black|

## TODO

Hardware:
- KeebDeck Keyboard: order + JLCPCB for PCB?
- mouse-like input:
    - trackball?
    - rotary encoder(s)?

Software:
- [x] add libdevic
    - [x] add stm32f4 port
        - initially just make a freertos-based port, then we will convert it in the future
    - [x] add synchronization abstractions to handle freertos/baremetal
        - [ ] convert stm32f4-freertos port to support baremetal
    - [x] add board configuration abstraction
    - [x] port SPI driver
    - [x] add ydp420h device
    - [ ] implement graphics layer abstraction
        - framebuffer: owns the framebuffer (native format or whatever else)
        - surface: implements graphics primitives used by the generic graphics library to draw onto the framebuffer
            - exposes optimized graphics primitives:
                - TODO
        - display driver: handles display-specific initialization and transmits the framebuffer (or part of it via dirty region tracking) via the preferred transport
- operating system architecture
    - tasks and priorities
        - input handling
        - display update
        - UI drawing
- tickless mode, sleep when idle
- dynamic CPU frequency scaling?
- use MPU for application tasks
