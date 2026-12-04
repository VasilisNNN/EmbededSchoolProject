#define MOTOR_IN1 GPIO_NUM_16
#define MOTOR_IN2 GPIO_NUM_17

#define ENCODER_A GPIO_NUM_7
#define ENCODER_B GPIO_NUM_15
#define ENCODER_COUNTS_PER_REVOLUTION 80
#define ENCODER_DIRECTION 1
#define ENCODER_GLITCH_FILTER_NS 10000
#define BOOT_BUTTON GPIO_NUM_0

#define PWM_FREQUENCY_HZ 2000
#define CONTROL_PERIOD_MS 5
#define LOG_PERIOD_MS 300
#define ANGLE_TOLERANCE_DEG 5
#define MIN_MOVING_PWM_PERCENT 50
#define SETPOINT_STEP_DEG 90.0f

//Speed/strength of reaction
#define PID_KP 0.3f
//Correction. Fixes the remaining angle error.
#define PID_KI 0.01f
//Braking. Slows the motor's reaction to prevent overshooting.
#define PID_KD 0.01f
