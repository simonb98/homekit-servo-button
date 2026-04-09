/**
 * @file servo.h
 * @brief Servo motor driver for button pressing mechanism
 */
#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Servo configuration
 */
typedef struct {
    int gpio_pin;           // GPIO pin connected to servo signal wire
    int angle_rest;         // Rest position angle (0-180)
    int angle_press;        // Press position angle (0-180)  
    int press_duration_ms;  // How long to hold the press position
} servo_config_t;

/**
 * @brief Initialize the servo motor
 * @param config Servo configuration
 * @return true on success, false on failure
 */
bool servo_init(const servo_config_t *config);

/**
 * @brief Perform a button press action
 * Moves servo to press position, holds, then returns to rest
 */
void servo_press_button(void);

/**
 * @brief Set servo to a specific angle
 * @param angle Angle in degrees (0-180)
 */
void servo_set_angle(int angle);

/**
 * @brief Move servo to rest position
 */
void servo_rest(void);

/**
 * @brief Deinitialize servo motor
 */
void servo_deinit(void);

#endif // SERVO_H

