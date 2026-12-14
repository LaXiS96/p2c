#pragma once

/**
 * Uses TIM10 for FreeRTOS task statistics generation
 *
 * Application must call `run_time_stats_tim10_irq_handler` in the TIM10 ISR
 */

#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() run_time_stats_timer_init()
#define portGET_RUN_TIME_COUNTER_VALUE() run_time_stats_timer_get()

void run_time_stats_timer_init(void);
uint32_t run_time_stats_timer_get(void);
void run_time_stats_tim10_irq_handler(void);
