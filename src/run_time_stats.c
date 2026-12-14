#include <run_time_stats.h>

#include <libopencm3/cm3/cortex.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/timer.h>

#include <libdevic/port/stm32f4.h>

static volatile uint16_t run_time_stats_timer_overflows = 0;

void run_time_stats_timer_init(void)
{
    devic_periph_reset(TIM10);
    devic_periph_enable(TIM10);
    // TIM10 is on APB2
    timer_set_prescaler(TIM10, (rcc_apb2_frequency / 10000) - 1);
    timer_set_period(TIM10, 0xFFFF);
    timer_set_counter(TIM10, 0);
    nvic_set_priority(NVIC_TIM1_UP_TIM10_IRQ, 14 << 4);
    nvic_enable_irq(NVIC_TIM1_UP_TIM10_IRQ);
    timer_clear_flag(TIM10, TIM_SR_UIF);
    timer_enable_irq(TIM10, TIM_DIER_UIE);
    timer_enable_counter(TIM10);
}

uint32_t run_time_stats_timer_get(void)
{
    CM_ATOMIC_CONTEXT();

    uint16_t high = run_time_stats_timer_overflows;
    uint16_t low = timer_get_counter(TIM10);

    // Account for an overflow whose interrupt is pending
    if (timer_get_flag(TIM10, TIM_SR_UIF))
    {
        high++;
        low = timer_get_counter(TIM10);
    }
    return ((uint32_t)high << 16) | low;
}

void run_time_stats_tim10_irq_handler(void)
{
#if configGENERATE_RUN_TIME_STATS == 1
    if (timer_get_flag(TIM10, TIM_SR_UIF))
    {
        run_time_stats_timer_overflows++;
        timer_clear_flag(TIM10, TIM_SR_UIF);
    }
#endif
}
