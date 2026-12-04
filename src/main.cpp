#include <math.h>
#include <stdio.h>

#include "esp_err.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "drv8833.h"
#include "encoder.h"
#include "pid.h"
#include "Config.h"

static const pid_config_t pid_config = {
    .kp = PID_KP,
    .ki = PID_KI,
    .kd = PID_KD,
    .output_min = -100.0f,
    .output_max = 100.0f,
    .integral_min = -500.0f,
    .integral_max = 500.0f,
};

float motor_pwm(float pid_output)
{
    if (pid_output == 0.0f) {
        return 0.0f;
    }

    float pwm = MIN_MOVING_PWM_PERCENT +
                fabsf(pid_output) *
                    (100.0f - MIN_MOVING_PWM_PERCENT) / 100.0f;

    if (pid_output < 0.0f) {
        pwm = -pwm;
    }

    return pwm;
}

extern "C" void app_main()
{
    drv8833_t motor = {};
    drv8833_config_t motor_config = {
        .in1 = {
            .gpio = MOTOR_IN1,
            .channel = LEDC_CHANNEL_0,
            .timer = LEDC_TIMER_0,
            .frequency_hz = PWM_FREQUENCY_HZ,
            .resolution = LEDC_TIMER_12_BIT,
            .duty = 0,
            .inverted = false,
        },
        .in2 = {
            .gpio = MOTOR_IN2,
            .channel = LEDC_CHANNEL_1,
            .timer = LEDC_TIMER_0,
            .frequency_hz = PWM_FREQUENCY_HZ,
            .resolution = LEDC_TIMER_12_BIT,
            .duty = 0,
            .inverted = false,
        },
    };
    drv8833_init(&motor, &motor_config);

    encoder_ctx_t encoder = {};
    encoder_init(&encoder,
                 ENCODER_A,
                 ENCODER_B,
                 GPIO_NUM_NC,
                 ENCODER_GLITCH_FILTER_NS);

    gpio_set_direction(BOOT_BUTTON, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BOOT_BUTTON, GPIO_PULLUP_ONLY);

    pid_controller_t pid = {};
    pid_init(&pid, &pid_config);

    int32_t initial_count = 0;
    encoder_read(&encoder, &initial_count);

    float setpoint_deg = 0.0f;
    bool button_was_pressed = false;

    printf("Press BOOT0 to add 90 degrees\n");

    while (1) {
        int32_t encoder_count = 0;
        encoder_read(&encoder, &encoder_count);

        float angle_deg =
            ((encoder_count - initial_count) * 360.0f /
             ENCODER_COUNTS_PER_REVOLUTION) *
            ENCODER_DIRECTION;

        bool button_pressed = gpio_get_level(BOOT_BUTTON) == 0;

        if (button_pressed && !button_was_pressed) {
            vTaskDelay(pdMS_TO_TICKS(50));

            if (gpio_get_level(BOOT_BUTTON) == 0) {
                
                setpoint_deg += SETPOINT_STEP_DEG;
                if(setpoint_deg >360) setpoint_deg = 0;
                pid_reset(&pid);
                printf("Target: %.1f deg\n", setpoint_deg);
            }

            button_was_pressed = true;
        }

        if (!button_pressed) {
            button_was_pressed = false;
        }

        int8_t pid_output = 0;
        pid_compute(&pid,
                    setpoint_deg,
                    angle_deg,
                    CONTROL_PERIOD_MS,
                    &pid_output);

        const bool at_target =
            fabsf(setpoint_deg - angle_deg) <= ANGLE_TOLERANCE_DEG;
        if (at_target) {
            pid_output = 0;
            pid_reset(&pid);
        }

        int16_t pwm = (int16_t)lroundf(motor_pwm(pid_output));
        if (at_target) {
            ESP_ERROR_CHECK(drv8833_brake(&motor));
        } else {
            drv8833_set_speed(&motor, pwm);
        }

        static int32_t log_counter = 0;
        log_counter += CONTROL_PERIOD_MS;
        if (log_counter >= LOG_PERIOD_MS) {
            log_counter = 0;
            printf("Angle: %.1f deg, target: %.1f deg, PWM: %d%%, brake: %s\n",
                   angle_deg,
                   setpoint_deg,
                   pwm,
                   at_target ? "on" : "off");
        }

        vTaskDelay(pdMS_TO_TICKS(CONTROL_PERIOD_MS));
    }
}
