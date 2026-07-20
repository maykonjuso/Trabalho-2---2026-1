#include "sensors_task.h"

#include "app_state.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define IR_LEFT_PIN GPIO_NUM_4
#define IR_RIGHT_PIN GPIO_NUM_5

#define TILT_PIN GPIO_NUM_33

#define POLL_PERIOD_MS 50

#define OBSTACLE_MANEUVER_HOLD_MS 1500
#define TILT_MANEUVER_HOLD_MS 1500

static void sensors_task(void *arg) {
    (void)arg;

    gpio_config_t ir_cfg = {
        .pin_bit_mask = (1ULL << IR_LEFT_PIN) | (1ULL << IR_RIGHT_PIN),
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

    TickType_t obstacle_left_maneuver_until = 0;
    TickType_t obstacle_right_maneuver_until = 0;
    TickType_t tilt_maneuver_until = 0;

    #define DEBOUNCE_LIMIT 3
    int left_debounce_cnt = 0;
    int right_debounce_cnt = 0;
    bool left_stable = false;
    bool right_stable = false;

    for (;;) {
        bool left_raw = (gpio_get_level(IR_LEFT_PIN) == 1);
        bool right_raw = (gpio_get_level(IR_RIGHT_PIN) == 1);
        bool tilt_raw = (gpio_get_level(TILT_PIN) == 0);

        // Filtro de Debounce para o Sensor Esquerdo
        if (left_raw) {
            if (left_debounce_cnt < DEBOUNCE_LIMIT) {
                left_debounce_cnt++;
            }
            if (left_debounce_cnt >= DEBOUNCE_LIMIT) {
                left_stable = true;
            }
        } else {
            if (left_debounce_cnt > 0) {
                left_debounce_cnt--;
            }
            if (left_debounce_cnt == 0) {
                left_stable = false;
            }
        }

        // Filtro de Debounce para o Sensor Direito
        if (right_raw) {
            if (right_debounce_cnt < DEBOUNCE_LIMIT) {
                right_debounce_cnt++;
            }
            if (right_debounce_cnt >= DEBOUNCE_LIMIT) {
                right_stable = true;
            }
        } else {
            if (right_debounce_cnt > 0) {
                right_debounce_cnt--;
            }
            if (right_debounce_cnt == 0) {
                right_stable = false;
            }
        }

        TickType_t now = xTaskGetTickCount();
        if (left_stable) {
            obstacle_left_maneuver_until = now + pdMS_TO_TICKS(OBSTACLE_MANEUVER_HOLD_MS);
        }
        if (right_stable) {
            obstacle_right_maneuver_until = now + pdMS_TO_TICKS(OBSTACLE_MANEUVER_HOLD_MS);
        }
        if (tilt_raw) {
            tilt_maneuver_until = now + pdMS_TO_TICKS(TILT_MANEUVER_HOLD_MS);
        }

        robot_state_t state = {
            .obstacle_left = left_stable,
            .obstacle_right = right_stable,
            .tilt = tilt_raw,
            .obstacle_left_maneuver = (now < obstacle_left_maneuver_until),
            .obstacle_right_maneuver = (now < obstacle_right_maneuver_until),
            .tilt_maneuver = (now < tilt_maneuver_until),
        };
        app_state_set(state);

        vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

void sensors_task_start(void) {
    xTaskCreate(sensors_task, "sensors_task", 2048, NULL, 5, NULL);
}
