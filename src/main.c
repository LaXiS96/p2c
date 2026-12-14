#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include <FreeRTOS.h>
#include <task.h>
#include <libopencm3/cm3/dwt.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/cm3/scb.h>
#include <libopencm3/stm32/exti.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>

#include <board.h>
#include <run_time_stats.h>
#include <libdevic/port/stm32f4.h>
#include <libdevic/device/ydp420.h>

#define print_duration(start, msg) \
    (printf(msg " %luus\n", (uint32_t)((dwt_read_cycle_counter() - (start)) / (84e6 / 1e6))))

static devic_spi_t spi_lcd = {};
static devic_ydp420_config_t lcd_config = {
    .spi = &spi_lcd,
    .cs = &(devic_gpio_t){.port = GPIOA, .pin = GPIO4},
    .dc = &(devic_gpio_t){.port = GPIOA, .pin = GPIO3},
};

static TaskHandle_t displayTaskHandle = NULL;

static void displayTask(void *pvParameters)
{
    devic_err_t err = DEVIC_OK;

    rcc_periph_clock_enable(RCC_GPIOA);
    gpio_mode_setup(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_NONE, GPIO0);
    nvic_set_priority(NVIC_EXTI0_IRQ, 5 << 4);
    nvic_clear_pending_irq(NVIC_EXTI0_IRQ);
    nvic_enable_irq(NVIC_EXTI0_IRQ);
    exti_select_source(EXTI0, GPIOA);
    exti_set_trigger(EXTI0, EXTI_TRIGGER_RISING);

    devic_ydp420_t lcd = {};
    err = devic_ydp420_init(&lcd, &lcd_config);
    printf("devic_ydp420_init: %ld\n", err);
    devic_ydp420_tearing_effect_line(&lcd, true);

    exti_enable_request(EXTI0);

    for (;;)
    {
        // Wait for TE signal on EXTI0 and flush the framebuffer
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // uint32_t start = dwt_read_cycle_counter();
        devic_ydp420_flush(&lcd);
        // print_duration(start, "flush");
    }
}

static void animationTask(void *pvParameters)
{
    uint16_t x = 0, y = 0, c = 0;
    uint8_t w = 8, h = 8;
    int8_t xd = +1, yd = +1;
    for (;;)
    {
        // uint32_t start = dwt_read_cycle_counter();
        switch (c % 4)
        {
        case 0:
            devic_ydp420_fill_rect(x, y, w, h, LCD_COLOR_OFF);
            break;
        case 1:
            devic_ydp420_fill_rect(x, y, w, h, LCD_COLOR_BLACK);
            break;
        case 2:
            devic_ydp420_fill_rect(x, y, w, h, LCD_COLOR_RED);
            break;
        case 3:
            devic_ydp420_fill_rect(x, y, w, h, LCD_COLOR_CYAN);
            break;
        }
        if ((xd < 0 && x == 0) || (xd > 0 && x + w >= LCD_WIDTH))
        {
            xd = -xd;
            c++;
        }
        if ((yd < 0 && y == 0) || (yd > 0 && y + h >= LCD_HEIGHT))
        {
            yd = -yd;
            c++;
        }
        x = x + xd;
        y = y + yd;
        // print_duration(start, "animation");
        vTaskDelay(1);
    }
}

static void blinkTask(void *pvParameters)
{
    for (;;)
    {
        gpio_toggle(GPIOC, GPIO13);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

int main(void)
{
    scb_set_priority_grouping(SCB_AIRCR_PRIGROUP_GROUP16_NOSUB);
    dwt_enable_cycle_counter();

    // TODO how do we get 100mhz? also: frequency scaling
    rcc_clock_setup_pll(&rcc_hse_25mhz_3v3[RCC_CLOCK_3V3_84MHZ]);

    rcc_periph_clock_enable(RCC_GPIOC);
    gpio_mode_setup(GPIOC, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO13);
    gpio_set_output_options(GPIOC, GPIO_OTYPE_OD, GPIO_OSPEED_2MHZ, GPIO13);

    devic_spi_init(&spi_lcd, &board_spi_lcd);

    xTaskCreate(blinkTask, "blink", configMINIMAL_STACK_SIZE, NULL, tskIDLE_PRIORITY + 1, NULL);
    xTaskCreate(displayTask, "display", configMINIMAL_STACK_SIZE, NULL, tskIDLE_PRIORITY + 1, &displayTaskHandle);
    xTaskCreate(animationTask, "animation", configMINIMAL_STACK_SIZE, NULL, tskIDLE_PRIORITY + 1, NULL);

    printf("vTaskStartScheduler\n");
    vTaskStartScheduler();
    printf("vTaskStartScheduler returned\n");

    for (;;)
        ;
}

void exti0_isr(void)
{
    exti_reset_request(EXTI0);
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    vTaskNotifyGiveFromISR(displayTaskHandle, &higherPriorityTaskWoken);
    portYIELD_FROM_ISR(higherPriorityTaskWoken);
}

void dma2_stream2_isr(void)
{
    devic_spi_dma_rx_irq_handler(&spi_lcd);
}

void dma2_stream3_isr(void)
{
    devic_spi_dma_tx_irq_handler(&spi_lcd);
}

void tim1_up_tim10_isr(void)
{
    run_time_stats_tim10_irq_handler();
}
