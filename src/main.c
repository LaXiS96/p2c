#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include <FreeRTOS.h>
#include <task.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/cm3/scb.h>
#include <libopencm3/stm32/exti.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>

#include <spi.h>
#include <st730x.h>

#define MS_TO_TICKS_CEIL(ms) (((TickType_t)(ms) * configTICK_RATE_HZ + 999) / 1000)

#define LCD_WIDTH 300
#define LCD_HEIGHT 400
#define LCD_STRIDE (LCD_WIDTH / 2) // 150bytes per 2 rows, 4pixels per byte in a 2x2 grid
#define LCD_DIRTY_SIZE (16 * LCD_STRIDE)
#define LCD_CA_MIN 5
#define LCD_CA_MAX 54
#define LCD_RA_MIN 0
#define LCD_RA_MAX 199

typedef enum
{
    LCD_COLOR_OFF = 0b000,
    LCD_COLOR_CYAN = 0b001,
    LCD_COLOR_RED = 0b100,
    LCD_COLOR_BLACK = 0b101,
} lcd_color_t;

static uint8_t fb[LCD_STRIDE * (LCD_HEIGHT / 2)] = {};
static uint16_t fbdx1 = LCD_WIDTH, fbdy1 = LCD_HEIGHT, fbdx2 = 0, fbdy2 = 0;
static uint8_t fbd[LCD_DIRTY_SIZE] = {};

static TaskHandle_t displayTaskHandle = NULL;

static bool lcd_is_selected(void) { return gpio_get(GPIOA, GPIO4) == 0; }
static void lcd_select(void) { gpio_clear(GPIOA, GPIO4); }
static void lcd_deselect(void) { gpio_set(GPIOA, GPIO4); }
static void lcd_set_command(void) { gpio_clear(GPIOA, GPIO3); }
static void lcd_set_data(void) { gpio_set(GPIOA, GPIO3); }

static void lcd_send_data(uint8_t *data, size_t len)
{
    lcd_set_data();
    spiWrite(data, len);
}

static void lcd_send_command(st730x_command_t command)
{
    lcd_set_command();
    spiWrite(&command, 1);
}

static void lcd_send(st730x_command_t command, uint8_t *data, size_t len)
{
    lcd_send_command(command);
    lcd_send_data(data, len);
}

static void st7305_init(void)
{
    // From Osptek sample code
    lcd_send(ST730X_CMD_NVMLOADCTRL, (uint8_t[]){0x13, 0x02}, 2);
    lcd_send(ST730X_CMD_BSTEN, (uint8_t[]){0x01}, 1);
    lcd_send(ST730X_CMD_GCTRL, (uint8_t[]){0x12, 0x0A}, 2);
    lcd_send(ST730X_CMD_VSHPCTRL, (uint8_t[]){0x73, 0x3E, 0x3C, 0x3C}, 4);
    lcd_send(ST730X_CMD_VSLPCTRL, (uint8_t[]){0x00, 0x21, 0x23, 0x23}, 4);
    lcd_send(ST730X_CMD_VSHNCTRL, (uint8_t[]){0x32, 0x5C, 0x5A, 0x5A}, 4);
    lcd_send(ST730X_CMD_VSLNCTRL, (uint8_t[]){0x32, 0x35, 0x37, 0x37}, 4);
    lcd_send(ST730X_CMD_OSCSET, (uint8_t[]){0x80, 0xE9}, 2);
    lcd_send(ST730X_CMD_FRCTRL, (uint8_t[]){0x12}, 1);
    lcd_send(ST730X_CMD_GTUPEQH, (uint8_t[]){0xE5, 0xF6, 0x17, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x71}, 10);
    lcd_send(ST730X_CMD_GTUPEQL, (uint8_t[]){0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45}, 8);
    lcd_send(ST730X_CMD_GTCON, (uint8_t[]){0x32, 0x03, 0x1F}, 3);
    lcd_send(ST730X_CMD_SOUEQ, (uint8_t[]){0x13, 0xB0, 0x64}, 3);
    lcd_send(ST730X_CMD_GATESET, (uint8_t[]){0x64}, 1);
    lcd_send_command(ST730X_CMD_SLPOUT);
    vTaskDelay(pdMS_TO_TICKS(120));
    lcd_send(ST730X_CMD_VSHLSEL, (uint8_t[]){0x00, 0x36, 0x48}, 3);
    lcd_send(ST730X_CMD_DTFORM, (uint8_t[]){0x11}, 1);
    lcd_send(ST730X_CMD_GAMAMS, (uint8_t[]){0x20}, 1);
    lcd_send(ST730X_CMD_PNLSET, (uint8_t[]){0x29}, 1);
    lcd_send(ST730X_CMD_CASET, (uint8_t[]){0x12, 0x2A}, 2);
    lcd_send(ST730X_CMD_RASET, (uint8_t[]){0x00, 0xC7}, 2);
    lcd_send(ST730X_CMD_TEON, (uint8_t[]){0x00}, 1);
    lcd_send(ST730X_CMD_AUTOPWRCTRL, (uint8_t[]){0xFF}, 1);
    lcd_send_command(ST730X_CMD_HPM);
    lcd_send_command(ST730X_CMD_DISPON);
    lcd_send_command(ST730X_CMD_INVOFF);
    // st7305_send(ST730X_CMD_CLRAM, (uint8_t){0x4F}, 1);
}

static st730x_status_t st7306_status(void)
{
    bool deselect = false;
    if (!lcd_is_selected())
    {
        lcd_select();
        deselect = true;
    }
    uint8_t buf[3] = {};
    lcd_send_command(ST730X_CMD_RDDST);
    lcd_set_data();
    spiRead(buf, 3);
    if (deselect)
        lcd_deselect();
    return (buf[0] << 16) | (buf[1] << 8) | buf[2];
}

static void st7306_init(void)
{
    lcd_deselect();

    // If SWRESET is sent during sleep in, must wait 120ms before sending SLPOUT
    st730x_status_t status = st7306_status();

    lcd_select();
    lcd_send_command(ST730X_CMD_SWRESET);
    TickType_t deadline = (status & ST730X_STATUS_SLOUT)
                              ? 0
                              : xTaskGetTickCount() + pdMS_TO_TICKS(120);
    vTaskDelay(MS_TO_TICKS_CEIL(5));

    // Enable RAM clear
    lcd_send(ST730X_CMD_CLRAM, (uint8_t[]){0xCF}, 1);

    // Disable loading stored NVM settings
    lcd_send(ST730X_CMD_NVMLOADCTRL, (uint8_t[]){0x17, 0x00}, 2);
    // Enable booster
    lcd_send(ST730X_CMD_BSTEN, (uint8_t[]){0x01}, 1);
    // Gate voltage: high=17V, low=-10V (default: 0x0E=15V, 0x0A=-10V)
    // Value from Osptek initialization
    lcd_send(ST730X_CMD_GCTRL, (uint8_t[]){0x12, 0x0A}, 2);

    // Source high positive voltage (4 modes)
    // Default: 0x41=5V
    // Formula: value * 0.02 + 3.7 V
    lcd_send(ST730X_CMD_VSHPCTRL, (uint8_t[]){0x41 /*0x2C 115*/, 0x41, 0x41, 0x41}, 4);
    // Source low positive voltage (4 modes)
    // Default: 0x32=1V
    // Formula: value * 0.02 V
    lcd_send(ST730X_CMD_VSLPCTRL, (uint8_t[]){0x32 /*0x26 0*/, 0x32, 0x32, 0x32}, 4);
    // Source high negative voltage (4 modes)
    // Default: 0x46=-3.9V
    // Formula: -(value * 0.02 + 2.5) V
    lcd_send(ST730X_CMD_VSHNCTRL, (uint8_t[]){0x46 /*0x42 50*/, 0x46, 0x46, 0x46}, 4);
    // Source low negative voltage (4 modes)
    // Default: 0x46=-0.4V
    // Formula: 1 - (value * 0.02) V
    lcd_send(ST730X_CMD_VSLNCTRL, (uint8_t[]){0x46 /*0x32 50*/, 0x46, 0x46, 0x46}, 4);

    // Oscillator: enabled, 0xA6 = 32Hz max HPM frame rate (0x80 = 51Hz max)
    lcd_send(ST730X_CMD_OSCSET, (uint8_t[]){0xA6, 0xE9}, 2);
    // Frame rate: HPM @32Hz max -> bit[4] 0=16Hz, 1=32Hz
    //             HPM @51Hz max -> bit[4] 0=25.5Hz, 1=51Hz
    //             LPM bit[2:0] -> 0=.25Hz, 1=.5Hz, 2=1Hz, 3=2Hz, 4=4Hz, 5=8Hz
    lcd_send(ST730X_CMD_FRCTRL, (uint8_t[]){0x12}, 1);

    // HPM gate waveform
    // Default: {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45}
    // Values from Osptek initialization, fixes flickering red pixels
    lcd_send(ST730X_CMD_GTUPEQH, (uint8_t[]){0xE5, 0xF6, 0x17, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x71}, 10);
    // LPM gate waveform
    // Default: {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45}
    lcd_send(ST730X_CMD_GTUPEQL, (uint8_t[]){0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45}, 8);

    // TODO this is documented for ST7305 only
    // lcd_send(ST730X_CMD_GTCON, (uint8_t[]){0x32, 0x03, 0x1F}, 3);

    // TODO this is documented for ST7305 only
    // lcd_send(ST730X_CMD_PowerModeCTRL, (uint8_t[]){0xC1, 0x41, 0x26}, 3);

    // Enable source EQ (default) (?)
    lcd_send(ST730X_CMD_SOUEQ, (uint8_t[]){0x13}, 1);
    // Number of display lines (gates) (LSB is 4 lines, max 480 lines)
    lcd_send(ST730X_CMD_GATESET, (uint8_t[]){100}, 1);

    TickType_t now = xTaskGetTickCount();
    if (deadline != 0 && (int32_t)(deadline - now) > 0)
        vTaskDelay(deadline - now);

    lcd_send_command(ST730X_CMD_SLPOUT);
    vTaskDelay(MS_TO_TICKS_CEIL(5));

    // Use voltage mode 1, as set in VSHPCTRL/VSLPCTRL/VSHNCTRL/VSLNCTRL
    lcd_send(ST730X_CMD_VSHLSEL, (uint8_t[]){0}, 1);

    // RAM addressing order
    // Note: red and cyan colors switch between 0x00 and 0x48 (why?)
    lcd_send(ST730X_CMD_MADCTL,
             (uint8_t[]){
                 // 0x00 // Top right origin in portrait, MX=0 DO=0
                 0x48 // Top left origin in portrait, MX=1 DO=1
                 // 0x4C // MX=1 DO=1 GS=1
             },
             1);

    // Data written as 3 bytes for 24 bits
    lcd_send(ST730X_CMD_DTFORM, (uint8_t[]){0x11}, 1);
    // Gamma mode: mono
    lcd_send(ST730X_CMD_GAMAMS, (uint8_t[]){0x20}, 1);
    // Gate scan and panel layout: 1-Dot inversion, Frame interval, One Line Interlace
    lcd_send(ST730X_CMD_PNLSET, (uint8_t[]){0x29}, 1);

    // lcd_send_command(ST730X_CMD_TEOFF);
    lcd_send(ST730X_CMD_TEON, (uint8_t[]){0x00}, 1);

    // Disable RAM clear
    lcd_send(ST730X_CMD_CLRAM, (uint8_t[]){0x4F}, 1);
    // Enable auto power down (?)
    lcd_send(ST730X_CMD_AUTOPWRCTRL, (uint8_t[]){0xFF}, 1);

    lcd_send_command(ST730X_CMD_HPM);
    lcd_send_command(ST730X_CMD_INVOFF);
    lcd_send_command(ST730X_CMD_DISPON);

    lcd_deselect();
}

static void lcd_set_pixel(uint8_t *fb, uint16_t x, uint16_t y, lcd_color_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT)
        return;

    if (x < fbdx1)
        fbdx1 = x;
    if (x > fbdx2)
        fbdx2 = x;
    if (y < fbdy1)
        fbdy1 = y;
    if (y > fbdy2)
        fbdy2 = y;

    uint32_t offset = (y / 2) * LCD_STRIDE + (x / 2);
    uint8_t bit = 5 - (x % 2) * 4 - (y % 2);
    uint8_t mask = 0b101 << bit;
    fb[offset] = (fb[offset] & ~mask) | (color << bit);
}

static void lcd_fill_rect(uint8_t *fb, uint16_t x, uint16_t y, uint16_t w, uint16_t h, lcd_color_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT || w == 0 || h == 0)
        return;

    if (x + w > LCD_WIDTH)
        w = LCD_WIDTH - x;
    if (y + h > LCD_HEIGHT)
        h = LCD_HEIGHT - y;

    if (x < fbdx1)
        fbdx1 = x;
    if (x + w > fbdx2)
        fbdx2 = x + w - 1;
    if (y < fbdy1)
        fbdy1 = y;
    if (y + h > fbdy2)
        fbdy2 = y + h - 1;

    uint8_t fill = (color << 5) | (color << 4) | (color << 1) | color;
    uint16_t x_end = x + w,
             y_end = y + h,
             x1 = x / 2,
             y1 = y / 2,
             x2 = (x_end + 1) / 2,
             y2 = (y_end + 1) / 2;
    for (uint16_t cy = y1; cy < y2; cy++)
    {
        uint8_t row_mask = 0xFF;
        if (cy == y1 && (y & 1)) // Odd starting Y coordinate -> modify lower pixels
            row_mask &= 0x55;
        if (cy == y2 - 1 && (y_end & 1)) // Odd ending Y coordinate -> modify upper pixels
            row_mask &= 0xAA;

        for (uint16_t cx = x1; cx < x2; cx++)
        {
            uint8_t mask = row_mask;
            if (cx == x1 && (x & 1)) // Odd starting X coordinate -> modify right pixels
                mask &= 0x0F;
            if (cx == x2 - 1 && (x_end & 1)) // Odd ending X coordinate -> modify left pixels
                mask &= 0xF0;

            size_t index = cy * LCD_STRIDE + cx;
            if (mask == 0xFF)
                fb[index] = fill;
            else
                fb[index] = (fb[index] & ~mask) | (fill & mask);
        }
    }
}

static void lcd_flush(void)
{
    if (fbdx1 == LCD_WIDTH && fbdy1 == LCD_HEIGHT && fbdx2 == 0 && fbdy2 == 0)
        return;

    // Align dirty rect to display RAM addresses
    // Each display RAM address stores 3bytes = 6x2pixels
    // 50 column addresses = 150bytes = 300x2pixels
    uint8_t col1 = fbdx1 / 6,
            col2 = fbdx2 / 6,
            row1 = fbdy1 / 2,
            row2 = fbdy2 / 2;

    // Send dirty region only if small enough, otherwise send the full framebuffer
    if ((col2 - col1 + 1) * 3 * (row2 - row1 + 1) < LCD_DIRTY_SIZE)
    {
        size_t i = 0;
        for (size_t r = row1; r < row2 + 1; r++)
            for (size_t c = col1 * 3; c < (col2 + 1) * 3; c++)
                fbd[i++] = fb[r * LCD_STRIDE + c];

        // Column address 0 is at top right in portrait, so we invert column addresses
        lcd_select();
        lcd_send(ST730X_CMD_CASET, (uint8_t[]){LCD_CA_MAX - col2, LCD_CA_MAX - col1}, 2);
        lcd_send(ST730X_CMD_RASET, (uint8_t[]){LCD_RA_MIN + row1, LCD_RA_MIN + row2}, 2);
        lcd_send_command(ST730X_CMD_RAMWR);
        lcd_send_data(fbd, i);
        lcd_deselect();
    }
    else
    {
        lcd_select();
        lcd_send(ST730X_CMD_CASET, (uint8_t[]){LCD_CA_MIN, LCD_CA_MAX}, 2);
        lcd_send(ST730X_CMD_RASET, (uint8_t[]){LCD_RA_MIN, LCD_RA_MAX}, 2);
        lcd_send_command(ST730X_CMD_RAMWR);
        lcd_send_data(fb, sizeof(fb));
        lcd_deselect();
    }

    fbdx1 = LCD_WIDTH;
    fbdy1 = LCD_HEIGHT;
    fbdx2 = 0;
    fbdy2 = 0;
}

static void st7306_test(void)
{
    lcd_fill_rect(fb, 0, 0, 100, 100, LCD_COLOR_OFF);
    lcd_fill_rect(fb, 100, 0, 100, 100, LCD_COLOR_BLACK);
    lcd_fill_rect(fb, 200, 0, 100, 100, LCD_COLOR_CYAN);
    lcd_fill_rect(fb, 0, 100, 100, 100, LCD_COLOR_RED);
    lcd_fill_rect(fb, 100, 100, 100, 100, LCD_COLOR_OFF);
    lcd_fill_rect(fb, 200, 100, 100, 100, LCD_COLOR_BLACK);
    lcd_fill_rect(fb, 0, 200, 100, 100, LCD_COLOR_CYAN);
    lcd_fill_rect(fb, 100, 200, 100, 100, LCD_COLOR_RED);
    lcd_fill_rect(fb, 200, 200, 100, 100, LCD_COLOR_OFF);
    lcd_fill_rect(fb, 0, 300, 100, 100, LCD_COLOR_BLACK);
    lcd_fill_rect(fb, 100, 300, 100, 100, LCD_COLOR_CYAN);
    lcd_fill_rect(fb, 200, 300, 100, 100, LCD_COLOR_RED);

    lcd_flush();

    // memset(fb, 0, sizeof(fb));
    // lcd_select();
    // lcd_send_command(ST730X_CMD_RAMRD);
    // lcd_set_data();
    // spiRead(fb, len);
    // lcd_deselect();
}

static void displayTask(void *pvParameters)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    gpio_mode_setup(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_NONE, GPIO0);
    nvic_set_priority(NVIC_EXTI0_IRQ, 5 << 4);
    nvic_clear_pending_irq(NVIC_EXTI0_IRQ);
    nvic_enable_irq(NVIC_EXTI0_IRQ);
    exti_select_source(EXTI0, GPIOA);
    exti_set_trigger(EXTI0, EXTI_TRIGGER_RISING);

    // st7305_init();
    st7306_init();
    // vTaskDelay(1);
    // st7306_test();

    exti_enable_request(EXTI0);

    uint16_t x = 0, y = 0, c = 0;
    uint8_t w = 7, h = 7;
    int8_t xd = +1, yd = +1;
    for (;;)
    {
        // Wait for EXTI0
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Flush framebuffer (blocking)
        lcd_flush();

        // lcd_fill_rect(fb, x, y, w, h, LCD_COLOR_OFF);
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
        switch (c % 3)
        {
        case 0:
            lcd_fill_rect(fb, x, y, w, h, LCD_COLOR_BLACK);
            break;
        case 1:
            lcd_fill_rect(fb, x, y, w, h, LCD_COLOR_RED);
            break;
        case 2:
            lcd_fill_rect(fb, x, y, w, h, LCD_COLOR_CYAN);
            break;
        }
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

    // TODO how do we get 100mhz? also: frequency scaling
    rcc_clock_setup_pll(&rcc_hse_25mhz_3v3[RCC_CLOCK_3V3_84MHZ]);

    rcc_periph_clock_enable(RCC_GPIOC);
    gpio_mode_setup(GPIOC, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO13);
    gpio_set_output_options(GPIOC, GPIO_OTYPE_OD, GPIO_OSPEED_2MHZ, GPIO13);

    // PA3=D/C, PA4=CS
    rcc_periph_clock_enable(RCC_GPIOA);
    gpio_mode_setup(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO3 | GPIO4);
    gpio_set_output_options(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_100MHZ, GPIO3 | GPIO4);

    spiInit();

    xTaskCreate(blinkTask, "blink", configMINIMAL_STACK_SIZE, NULL, tskIDLE_PRIORITY + 1, NULL);

    xTaskCreate(displayTask, "display", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 1, &displayTaskHandle);

    printf("vTaskStartScheduler\n");
    vTaskStartScheduler();
    printf("vTaskStartScheduler returned\n");

    for (;;)
        ;
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    taskDISABLE_INTERRUPTS();
    printf("%s stack overflow\n", pcTaskName);
    for (;;)
        ;
}

void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    printf("malloc() failed\n");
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
