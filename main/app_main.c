/**
 * @file app_main.c
 * @brief HomeKit Servo Button - Control a servo to press physical buttons via HomeKit
 *
 * This creates a HomeKit Garage Door Opener accessory. When activated in HomeKit:
 * 1. Servo moves to press position (simulating a gate button press)
 * 2. Holds briefly to simulate button press
 * 3. Returns to rest position
 * 4. Door state transitions are simulated (Closed → Opening → Open → Closing → Closed)
 */
#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <driver/gpio.h>

#include <hap.h>
#include <hap_apple_servs.h>
#include <hap_apple_chars.h>

#include <app_wifi.h>
#include <app_hap_setup_payload.h>

#include "servo.h"

static const char *TAG = "HAP servo-button";

#define APP_TASK_PRIORITY  1
#define APP_TASK_STACKSIZE 4 * 1024
#define APP_TASK_NAME      "hap_servo_button"

// ============================================================================
// CONFIGURATION - Adjust these for your setup!
// ============================================================================
#define SERVO_GPIO          GPIO_NUM_13  // GPIO pin for servo signal
#define SERVO_ANGLE_REST    0            // Rest position (degrees)
#define SERVO_ANGLE_PRESS   90           // Press position (degrees)
#define SERVO_PRESS_MS      300          // How long to hold the press (ms)

// Simulated door transition time (seconds)
#define DOOR_TRANSITION_SECS  15         // Time for door to fully open/close
// ============================================================================

// Door state values (HAP spec)
#define DOOR_STATE_OPEN     0
#define DOOR_STATE_CLOSED   1
#define DOOR_STATE_OPENING  2
#define DOOR_STATE_CLOSING  3
#define DOOR_STATE_STOPPED  4

// Target door state values (HAP spec)
#define TARGET_STATE_OPEN   0
#define TARGET_STATE_CLOSED 1

static hap_char_t *s_current_door_state_char = NULL;
static hap_char_t *s_target_door_state_char = NULL;
static hap_char_t *s_obstruction_char = NULL;
static uint8_t s_current_door_state = DOOR_STATE_CLOSED;

/**
 * @brief Task that simulates door state transitions after a button press
 */
static void door_transition_task(void *p)
{
    uint8_t target = (uint8_t)(uintptr_t)p;
    hap_val_t val;

    if (target == TARGET_STATE_OPEN) {
        // Closed → Opening → Open
        ESP_LOGI(TAG, "Door opening...");
        s_current_door_state = DOOR_STATE_OPENING;
        val.u = DOOR_STATE_OPENING;
        hap_char_update_val(s_current_door_state_char, &val);

        vTaskDelay(pdMS_TO_TICKS(DOOR_TRANSITION_SECS * 1000));

        ESP_LOGI(TAG, "Door open");
        s_current_door_state = DOOR_STATE_OPEN;
        val.u = DOOR_STATE_OPEN;
        hap_char_update_val(s_current_door_state_char, &val);
    } else {
        // Open → Closing → Closed
        ESP_LOGI(TAG, "Door closing...");
        s_current_door_state = DOOR_STATE_CLOSING;
        val.u = DOOR_STATE_CLOSING;
        hap_char_update_val(s_current_door_state_char, &val);

        vTaskDelay(pdMS_TO_TICKS(DOOR_TRANSITION_SECS * 1000));

        ESP_LOGI(TAG, "Door closed");
        s_current_door_state = DOOR_STATE_CLOSED;
        val.u = DOOR_STATE_CLOSED;
        hap_char_update_val(s_current_door_state_char, &val);
    }

    vTaskDelete(NULL);
}

/**
 * @brief Mandatory identify routine for HomeKit
 */
static int accessory_identify(hap_acc_t *ha)
{
    ESP_LOGI(TAG, "Accessory identified - pressing button as demo");
    servo_press_button();
    return HAP_SUCCESS;
}

/**
 * @brief Write callback for the garage door target state characteristic
 */
static int garage_door_write(hap_write_data_t write_data[], int count,
                             void *serv_priv, void *write_priv)
{
    for (int i = 0; i < count; i++) {
        hap_write_data_t *write = &write_data[i];

        if (!strcmp(hap_char_get_type_uuid(write->hc), HAP_CHAR_UUID_TARGET_DOOR_STATE)) {
            uint8_t target = write->val.u;
            ESP_LOGI(TAG, "Target door state: %s - pressing servo!",
                     target == TARGET_STATE_OPEN ? "OPEN" : "CLOSED");

            // Press the physical button
            servo_press_button();

            // Acknowledge the write
            *(write->status) = HAP_STATUS_SUCCESS;

            // Start simulated door transition in a separate task
            xTaskCreate(door_transition_task, "door_transition", 2048,
                        (void *)(uintptr_t)target, APP_TASK_PRIORITY, NULL);
        }
    }
    return HAP_SUCCESS;
}

/**
 * @brief Main application thread
 */
static void app_thread_entry(void *p)
{
    hap_acc_t *accessory;
    hap_serv_t *service;

    // Initialize servo
    servo_config_t servo_cfg = {
        .gpio_pin = SERVO_GPIO,
        .angle_rest = SERVO_ANGLE_REST,
        .angle_press = SERVO_ANGLE_PRESS,
        .press_duration_ms = SERVO_PRESS_MS
    };
    if (!servo_init(&servo_cfg)) {
        ESP_LOGE(TAG, "Failed to initialize servo!");
        vTaskDelete(NULL);
        return;
    }

    // Initialize HomeKit
    hap_init(HAP_TRANSPORT_WIFI);

    // Configure accessory
    hap_acc_cfg_t cfg = {
        .name = "Gate",
        .manufacturer = "DIY",
        .model = "ServoBtn01",
        .serial_num = "001122334455",
        .fw_rev = "2.0.0",
        .hw_rev = "1.0",
        .pv = "1.1.0",
        .identify_routine = accessory_identify,
        .cid = HAP_CID_GARAGE_DOOR_OPENER,
    };
    accessory = hap_acc_create(&cfg);

    uint8_t product_data[] = {'S','E','R','V','O','B','T','N'};
    hap_acc_add_product_data(accessory, product_data, sizeof(product_data));
    hap_acc_add_wifi_transport_service(accessory, 0);

    // Create garage door opener service (initial state: closed, no obstruction)
    service = hap_serv_garage_door_opener_create(DOOR_STATE_CLOSED, TARGET_STATE_CLOSED, false);
    hap_serv_add_char(service, hap_char_name_create("Gate"));
    hap_serv_set_write_cb(service, garage_door_write);

    // Store references to the characteristics
    s_current_door_state_char = hap_serv_get_char_by_uuid(service, HAP_CHAR_UUID_CURRENT_DOOR_STATE);
    s_target_door_state_char = hap_serv_get_char_by_uuid(service, HAP_CHAR_UUID_TARGET_DOOR_STATE);
    s_obstruction_char = hap_serv_get_char_by_uuid(service, HAP_CHAR_UUID_OBSTRUCTION_DETECTED);

    hap_acc_add_serv(accessory, service);
    hap_add_accessory(accessory);

#ifdef CONFIG_EXAMPLE_USE_HARDCODED_SETUP_CODE
    hap_set_setup_code(CONFIG_EXAMPLE_SETUP_CODE);
    hap_set_setup_id(CONFIG_EXAMPLE_SETUP_ID);
#ifdef CONFIG_APP_WIFI_USE_WAC_PROVISIONING
    app_hap_setup_payload(CONFIG_EXAMPLE_SETUP_CODE, CONFIG_EXAMPLE_SETUP_ID, true, cfg.cid);
#else
    app_hap_setup_payload(CONFIG_EXAMPLE_SETUP_CODE, CONFIG_EXAMPLE_SETUP_ID, false, cfg.cid);
#endif
#endif

    hap_enable_mfi_auth(HAP_MFI_AUTH_NONE);

    // Start WiFi and HomeKit
    app_wifi_init();
    hap_start();
    app_wifi_start(portMAX_DELAY);

    ESP_LOGI(TAG, "Gate controller ready! Waiting for HomeKit commands...");

    // Keep task alive
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    xTaskCreate(app_thread_entry, APP_TASK_NAME, APP_TASK_STACKSIZE,
                NULL, APP_TASK_PRIORITY, NULL);
}

