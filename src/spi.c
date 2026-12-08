#include <spi.h>

#include <stdio.h>

#include <FreeRTOS.h>
#include <task.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/spi.h>

static TaskHandle_t waitingTask = NULL;

#define SPI_TX_DMA_STREAM DMA_STREAM3
#define SPI_TX_DMA_CHANNEL DMA_SxCR_CHSEL_3
#define SPI_TX_DMA_IRQ NVIC_DMA2_STREAM3_IRQ
#define SPI_RX_DMA_STREAM DMA_STREAM2
#define SPI_RX_DMA_CHANNEL DMA_SxCR_CHSEL_3
#define SPI_RX_DMA_IRQ NVIC_DMA2_STREAM2_IRQ

void spiInit()
{
    // We use SPI1 with one half-duplex bidirectional data wire (MOSI in master mode)
    // SPI1: PA4=NSS, PA5=SCK, PA6=MISO, PA7=MOSI (GPIO AF5)
    rcc_periph_clock_enable(RCC_GPIOA);
    // Keep SCK low. We switch SCK between output and AF modes as needed because the SPI
    // peripheral doesn't drive SCK low when it's disabled
    gpio_clear(GPIOA, GPIO5);
    gpio_mode_setup(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO5);
    // SCK pin must be set to 100MHz, otherwise the last bit of each byte may be corrupted (errata 2.11.4)
    gpio_set_output_options(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_100MHZ, GPIO5);
    gpio_set_af(GPIOA, GPIO_AF5, GPIO5 | GPIO7);
    gpio_mode_setup(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO7);

    rcc_periph_clock_enable(RCC_DMA2);

    // TX DMA setup
    dma_stream_reset(DMA2, SPI_TX_DMA_STREAM);
    dma_channel_select(DMA2, SPI_TX_DMA_STREAM, SPI_TX_DMA_CHANNEL);
    dma_set_priority(DMA2, SPI_TX_DMA_STREAM, DMA_SxCR_PL_LOW);
    dma_set_peripheral_address(DMA2, SPI_TX_DMA_STREAM, (uint32_t)&SPI1_DR);
    dma_enable_memory_increment_mode(DMA2, SPI_TX_DMA_STREAM);
    dma_set_transfer_mode(DMA2, SPI_TX_DMA_STREAM, DMA_SxCR_DIR_MEM_TO_PERIPHERAL);
    dma_enable_transfer_complete_interrupt(DMA2, SPI_TX_DMA_STREAM);
    nvic_set_priority(SPI_TX_DMA_IRQ, 5 << 4);
    nvic_clear_pending_irq(SPI_TX_DMA_IRQ);
    nvic_enable_irq(SPI_TX_DMA_IRQ);

    // RX DMA setup
    dma_stream_reset(DMA2, SPI_RX_DMA_STREAM);
    dma_channel_select(DMA2, SPI_RX_DMA_STREAM, SPI_RX_DMA_CHANNEL);
    dma_set_priority(DMA2, SPI_RX_DMA_STREAM, DMA_SxCR_PL_LOW);
    dma_set_peripheral_address(DMA2, SPI_RX_DMA_STREAM, (uint32_t)&SPI1_DR);
    dma_enable_memory_increment_mode(DMA2, SPI_RX_DMA_STREAM);
    dma_set_transfer_mode(DMA2, SPI_RX_DMA_STREAM, DMA_SxCR_DIR_PERIPHERAL_TO_MEM);
    dma_enable_transfer_complete_interrupt(DMA2, SPI_RX_DMA_STREAM);
    nvic_set_priority(SPI_RX_DMA_IRQ, 5 << 4);
    nvic_clear_pending_irq(SPI_RX_DMA_IRQ);
    nvic_enable_irq(SPI_RX_DMA_IRQ);

    rcc_periph_reset_pulse(RST_SPI1);
    rcc_periph_clock_enable(RCC_SPI1);
    spi_set_master_mode(SPI1);
    // PCLK is APB2 clock for SPI1, divided by this prescaler
    spi_set_baudrate_prescaler(SPI1, SPI_CR1_BR_FPCLK_DIV_8);
    // Use one bidirectional data line
    spi_set_bidirectional_mode(SPI1);
    spi_enable_software_slave_management(SPI1);
    // Internal NSS line must be driven high or the peripheral won't work
    spi_set_nss_high(SPI1);
}

/** Chip Select must be managed by the caller */
void spiWrite(const uint8_t *data, size_t len)
{
    // TODO timeout and error handling

    bool dma = len >= 8;
    if (dma)
    {
        waitingTask = xTaskGetCurrentTaskHandle();

        dma_disable_stream(DMA2, SPI_TX_DMA_STREAM);
        while (DMA_SCR(DMA2, SPI_TX_DMA_STREAM) & DMA_SxCR_EN)
            ;
        dma_clear_interrupt_flags(DMA2, SPI_TX_DMA_STREAM, DMA_TCIF | DMA_HTIF | DMA_TEIF | DMA_DMEIF | DMA_FEIF);
        dma_set_memory_address(DMA2, SPI_TX_DMA_STREAM, (uint32_t)data);
        dma_set_number_of_data(DMA2, SPI_TX_DMA_STREAM, len);
        spi_enable_tx_dma(SPI1);
    }
    else
        spi_disable_tx_dma(SPI1);

    spi_set_bidirectional_transmit_only_mode(SPI1);
    gpio_mode_setup(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO5);
    spi_enable(SPI1);

    if (dma)
    {
        dma_enable_stream(DMA2, SPI_TX_DMA_STREAM);
        // Wait for notification from DMA stream interrupt
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }
    else
        for (size_t i = 0; i < len; i++)
            spi_send(SPI1, data[i]);

    while (!(SPI_SR(SPI1) & SPI_SR_TXE))
        ;
    while (SPI_SR(SPI1) & SPI_SR_BSY)
        ;

    gpio_mode_setup(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO5);
    spi_disable(SPI1);
}

void spiRead(uint8_t *data, size_t len)
{
    bool dma = len >= 8;
    if (dma)
    {
        waitingTask = xTaskGetCurrentTaskHandle();

        dma_disable_stream(DMA2, SPI_RX_DMA_STREAM);
        while (DMA_SCR(DMA2, SPI_RX_DMA_STREAM) & DMA_SxCR_EN)
            ;
        dma_clear_interrupt_flags(DMA2, SPI_RX_DMA_STREAM, DMA_TCIF | DMA_HTIF | DMA_TEIF | DMA_DMEIF | DMA_FEIF);
        dma_set_memory_address(DMA2, SPI_RX_DMA_STREAM, (uint32_t)data);
        dma_set_number_of_data(DMA2, SPI_RX_DMA_STREAM, len);
    }

    // Clear any pending condition (RXNE mainly)
    SPI_DR(SPI1);
    SPI_SR(SPI1);

    if (dma)
    {
        dma_enable_stream(DMA2, SPI_RX_DMA_STREAM);
        spi_enable_rx_dma(SPI1);
    }
    else
        spi_disable_rx_dma(SPI1);

    spi_set_bidirectional_receive_only_mode(SPI1);
    gpio_mode_setup(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO5);
    spi_enable(SPI1);

    if (dma)
        // Wait for notification from DMA stream interrupt
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    else
        for (size_t i = 0; i < len; i++)
            data[i] = spi_read(SPI1);

    // TODO see RM chapter 20.3.8 for properly terminating a bidirectional read
    // vTaskDelay(1);
    gpio_mode_setup(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO5);
    spi_disable(SPI1);
}

void dma2_stream2_isr()
{
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    if (dma_get_interrupt_flag(DMA2, DMA_STREAM2, DMA_TCIF))
    {
        dma_disable_stream(DMA2, DMA_STREAM2);
        dma_clear_interrupt_flags(DMA2, DMA_STREAM2, DMA_TCIF);

        vTaskNotifyGiveFromISR(waitingTask, &higherPriorityTaskWoken);
        portYIELD_FROM_ISR(higherPriorityTaskWoken);
    }
}

void dma2_stream3_isr()
{
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    if (dma_get_interrupt_flag(DMA2, DMA_STREAM3, DMA_TCIF))
    {
        dma_disable_stream(DMA2, DMA_STREAM3);
        dma_clear_interrupt_flags(DMA2, DMA_STREAM3, DMA_TCIF);

        vTaskNotifyGiveFromISR(waitingTask, &higherPriorityTaskWoken);
        portYIELD_FROM_ISR(higherPriorityTaskWoken);
    }
}
