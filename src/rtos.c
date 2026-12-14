#include <stdio.h>

#include <FreeRTOS.h>
#include <task.h>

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
