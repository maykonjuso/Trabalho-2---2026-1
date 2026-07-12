#include "sensors_task.h"

#include "app_state.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define IR_PIN GPIO_NUM_4

#define TILT_PIN GPIO_NUM_33

#define POLL_PERIOD_MS 50

#define OBSTACLE_MANEUVER_HOLD_MS 1500
#define TILT_MANEUVER_HOLD_MS 1500

static void sensors_task(void *arg) {
    (void)arg;

    gpio_config_t ir_cfg = {
        .pin_bit_mask = 1ULL << IR_PIN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&ir_cfg);

    gpio_config_t tilt_cfg = {
        .pin_bit_mask = 1ULL << TILT_PIN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&tilt_cfg);

    TickType_t obstacle_maneuver_until = 0;
    TickType_t tilt_maneuver_until = 0;

    for (;;) {
        bool obstacle_raw = (gpio_get_level(IR_PIN) == 0);
        bool tilt_raw = (gpio_get_level(TILT_PIN) == 0);

        TickType_t now = xTaskGetTickCount();
        if (obstacle_raw) {
            obstacle_maneuver_until = now + pdMS_TO_TICKS(OBSTACLE_MANEUVER_HOLD_MS);
        }
        if (tilt_raw) {
            tilt_maneuver_until = now + pdMS_TO_TICKS(TILT_MANEUVER_HOLD_MS);
        }

        robot_state_t state = {
            .obstacle = obstacle_raw,
            .tilt = tilt_raw,
            .obstacle_maneuver = (now < obstacle_maneuver_until),
            .tilt_maneuver = (now < tilt_maneuver_until),
        };
        app_state_set(state);

        vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

void sensors_task_start(void) {
    xTaskCreate(sensors_task, "sensors_task", 2048, NULL, 5, NULL);
}
