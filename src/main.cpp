
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#define LED1 GPIO_NUM_16
#define LED2 GPIO_NUM_17
#define LED3 GPIO_NUM_18

void led1_task(void *pvParameters)
{
    gpio_reset_pin(LED1);
    gpio_set_direction(LED1, GPIO_MODE_OUTPUT);

    while (1)
    {
        gpio_set_level(LED1, !gpio_get_level(LED1));
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

void led2_task(void *pvParameters)
{
    gpio_reset_pin(LED2);
    gpio_set_direction(LED2, GPIO_MODE_OUTPUT);

    while (1)
    {
        gpio_set_level(LED2, !gpio_get_level(LED2));
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void led3_task(void *pvParameters)
{
    gpio_reset_pin(LED3);
    gpio_set_direction(LED3, GPIO_MODE_OUTPUT);

    while (1)
    {
        gpio_set_level(LED3, !gpio_get_level(LED3));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    xTaskCreate(led1_task, "LED1", 2048, NULL, 1, NULL);
    xTaskCreate(led2_task, "LED2", 2048, NULL, 1, NULL);
    xTaskCreate(led3_task, "LED3", 2048, NULL, 1, NULL);
}

