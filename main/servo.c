/**
 * @file servo.c
 * @brief Servo motor driver using LEDC PWM
 * 
 * Standard servo specs:
 * - PWM frequency: 50Hz (20ms period)
 * - Pulse width: 500µs (0°) to 2500µs (180°)
 */
#include "servo.h"
#include <esp_log.h>
#include <driver/ledc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "servo";

// LEDC configuration
#define LEDC_TIMER          LEDC_TIMER_0
#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL        LEDC_CHANNEL_0
#define LEDC_DUTY_RES       LEDC_TIMER_13_BIT
#define LEDC_FREQUENCY      50  // 50Hz for servo

// Servo pulse width constants (in microseconds)
#define SERVO_MIN_PULSE_US  500   // 0 degrees
#define SERVO_MAX_PULSE_US  2500  // 180 degrees
#define SERVO_PERIOD_US     20000 // 20ms = 50Hz

// Store configuration
static servo_config_t s_config = {0};
static bool s_initialized = false;

/**
 * @brief Convert angle to LEDC duty cycle
 */
static uint32_t angle_to_duty(int angle)
{
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;
    
    // Calculate pulse width for this angle
    uint32_t pulse_us = SERVO_MIN_PULSE_US + 
        ((SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) * angle) / 180;
    
    // Convert to duty cycle (13-bit resolution = 8192 steps)
    uint32_t max_duty = (1 << LEDC_DUTY_RES) - 1;
    uint32_t duty = (pulse_us * max_duty) / SERVO_PERIOD_US;
    
    return duty;
}

bool servo_init(const servo_config_t *config)
{
    if (config == NULL) {
        ESP_LOGE(TAG, "Invalid config");
        return false;
    }
    
    s_config = *config;
    
    // Configure LEDC timer
    ledc_timer_config_t timer_conf = {
        .speed_mode       = LEDC_MODE,
        .duty_resolution  = LEDC_DUTY_RES,
        .timer_num        = LEDC_TIMER,
        .freq_hz          = LEDC_FREQUENCY,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    esp_err_t err = ledc_timer_config(&timer_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure LEDC timer: %s", esp_err_to_name(err));
        return false;
    }

    // Configure LEDC channel
    ledc_channel_config_t channel_conf = {
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL,
        .timer_sel      = LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = s_config.gpio_pin,
        .duty           = angle_to_duty(s_config.angle_rest),
        .hpoint         = 0
    };
    err = ledc_channel_config(&channel_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure LEDC channel: %s", esp_err_to_name(err));
        return false;
    }

    s_initialized = true;
    ESP_LOGI(TAG, "Servo initialized on GPIO %d (rest=%d°, press=%d°)", 
             s_config.gpio_pin, s_config.angle_rest, s_config.angle_press);
    
    return true;
}

void servo_set_angle(int angle)
{
    if (!s_initialized) return;
    
    uint32_t duty = angle_to_duty(angle);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
    ESP_LOGD(TAG, "Servo angle: %d° (duty: %lu)", angle, duty);
}

void servo_rest(void)
{
    servo_set_angle(s_config.angle_rest);
}

void servo_press_button(void)
{
    if (!s_initialized) {
        ESP_LOGW(TAG, "Servo not initialized");
        return;
    }
    
    ESP_LOGI(TAG, "Pressing button...");
    
    // Move to press position
    servo_set_angle(s_config.angle_press);
    
    // Hold for specified duration
    vTaskDelay(pdMS_TO_TICKS(s_config.press_duration_ms));
    
    // Return to rest position
    servo_set_angle(s_config.angle_rest);
    
    ESP_LOGI(TAG, "Button press complete");
}

void servo_deinit(void)
{
    if (s_initialized) {
        ledc_stop(LEDC_MODE, LEDC_CHANNEL, 0);
        s_initialized = false;
        ESP_LOGI(TAG, "Servo deinitialized");
    }
}

