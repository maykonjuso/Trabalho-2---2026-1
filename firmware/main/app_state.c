#include "app_state.h"

#include <string.h>
#include "freertos/semphr.h"

QueueHandle_t g_state_queue = NULL;
QueueHandle_t g_command_queue = NULL;

static SemaphoreHandle_t s_state_mutex = NULL;
static robot_state_t s_state = {0};

void app_state_init(void) {
    s_state_mutex = xSemaphoreCreateMutex();
    g_state_queue = xQueueCreate(1, sizeof(robot_state_t));
    g_command_queue = xQueueCreate(4, sizeof(robot_command_t));
}

void app_state_set(robot_state_t new_state) {
    bool changed;

    xSemaphoreTake(s_state_mutex, portMAX_DELAY);
    changed = (memcmp(&s_state, &new_state, sizeof(robot_state_t)) != 0);
    s_state = new_state;
    xSemaphoreGive(s_state_mutex);

    if (changed) {
        xQueueOverwrite(g_state_queue, &new_state);
    }
}

robot_state_t app_state_get(void) {
    robot_state_t copy;
    xSemaphoreTake(s_state_mutex, portMAX_DELAY);
    copy = s_state;
    xSemaphoreGive(s_state_mutex);
    return copy;
}
