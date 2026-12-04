#include <math.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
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

static adc_oneshot_unit_handle_t potentiometer_adc_handle;
static adc_channel_t potentiometer_adc_channel;

static void potentiometer_init()
{
    adc_unit_t adc_unit;
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(
        POTENTIOMETER_GPIO, &adc_unit, &potentiometer_adc_channel));

    adc_oneshot_unit_init_cfg_t adc_init_config = {};
    adc_init_config.unit_id = adc_unit;
    adc_init_config.ulp_mode = ADC_ULP_MODE_DISABLE;
    ESP_ERROR_CHECK(
        adc_oneshot_new_unit(&adc_init_config, &potentiometer_adc_handle));

    const adc_oneshot_chan_cfg_t channel_config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        potentiometer_adc_handle, potentiometer_adc_channel, &channel_config));
}

static float potentiometer_read_setpoint_deg()
{
    int raw_sum = 0;
    for (int i = 0; i < 8; ++i) {
        int sample = 0;
        ESP_ERROR_CHECK(adc_oneshot_read(
            potentiometer_adc_handle, potentiometer_adc_channel, &sample));
        raw_sum += sample;
    }

    const float raw_average = (float)raw_sum / 8.0f;
    static bool filter_initialized = false;
    static float filtered_raw = 0.0f;
    if (!filter_initialized) {
        filtered_raw = raw_average;
        filter_initialized = true;
    } else {
        filtered_raw += 0.25f * (raw_average - filtered_raw);
    }

    if (filtered_raw < 0.0f) {
        filtered_raw = 0.0f;
    } else if (filtered_raw > POTENTIOMETER_ADC_MAX_RAW) {
        filtered_raw = POTENTIOMETER_ADC_MAX_RAW;
    }

    return (filtered_raw / POTENTIOMETER_ADC_MAX_RAW) *
           POTENTIOMETER_MAX_ANGLE_DEG;
}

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

static float nearest_setpoint_deg(float setpoint_deg, float angle_deg)
{
    float error = fmodf(setpoint_deg - angle_deg, 360.0f);
    if (error > 180.0f) {
        error -= 360.0f;
    } else if (error < -180.0f) {
        error += 360.0f;
    }
    return angle_deg + error;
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

    potentiometer_init();

    pid_controller_t pid = {};
    pid_init(&pid, &pid_config);

    int32_t initial_count = 0;
    encoder_read(&encoder, &initial_count);

    printf("Set the target angle with the potentiometer (0-%.0f degrees)\n",
           POTENTIOMETER_MAX_ANGLE_DEG);

    while (1) {
        int32_t encoder_count = 0;
        encoder_read(&encoder, &encoder_count);

        float angle_deg =
            ((encoder_count - initial_count) * 360.0f /
             ENCODER_COUNTS_PER_REVOLUTION) *
            ENCODER_DIRECTION;
        const float setpoint_deg =
            nearest_setpoint_deg(potentiometer_read_setpoint_deg(), angle_deg);

        int8_t pid_output = 0;
        pid_compute(&pid,
                    setpoint_deg,
                    angle_deg,
                    CONTROL_PERIOD_MS,
                    &pid_output);

        if (fabsf(setpoint_deg - angle_deg) <= ANGLE_TOLERANCE_DEG) {
            pid_output = 0;
            pid_reset(&pid);
        }

        int16_t pwm = (int16_t)lroundf(motor_pwm(pid_output));
        drv8833_set_speed(&motor, pwm);

        static int32_t log_counter = 0;
        log_counter += CONTROL_PERIOD_MS;
        if (log_counter >= LOG_PERIOD_MS) {
            log_counter = 0;
            printf("Angle: %.1f deg, target: %.1f deg, PWM: %d%%\n",
                   angle_deg,
                   setpoint_deg,
                   pwm);
        }

        vTaskDelay(pdMS_TO_TICKS(CONTROL_PERIOD_MS));
    }
}
