#pragma once

#include <libdevic.h>
#include <libdevic/port/stm32f4.h>
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/spi.h>

static const devic_spi_config_t board_spi_lcd = {
    .spi = SPI1,
    .sck = &(devic_gpio_t){
        .port = GPIOA,
        .pin = GPIO5,
        .af = GPIO_AF5,
    },
    .mosi = &(devic_gpio_t){
        .port = GPIOA,
        .pin = GPIO7,
        .af = GPIO_AF5,
    },
    // .miso = ,
    .baudrate = SPI_CR1_BR_FPCLK_DIV_8,
    .bidirectional = true,
    .dma_tx = &(devic_dma_config_t){
        .dma = DMA2,
        .stream = DMA_STREAM3,
        .channel = DMA_SxCR_CHSEL_3,
        .priority = DMA_SxCR_PL_LOW,
        .irq = NVIC_DMA2_STREAM3_IRQ,
        .irq_priority = 5 << 4,
    },
    .dma_rx = &(devic_dma_config_t){
        .dma = DMA2,
        .stream = DMA_STREAM2,
        .channel = DMA_SxCR_CHSEL_3,
        .priority = DMA_SxCR_PL_LOW,
        .irq = NVIC_DMA2_STREAM2_IRQ,
        .irq_priority = 5 << 4,
    },
};
