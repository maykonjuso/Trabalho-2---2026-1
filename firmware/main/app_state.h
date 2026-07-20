#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef struct {
    bool obstacle_left;
    bool obstacle_right;
    bool tilt;
    bool obstacle_left_maneuver;
    bool obstacle_right_maneuver;
    bool tilt_maneuver;
} robot_state_t;

typedef enum {
    ROBOT_CMD_IDENTIFY = 0,
} robot_command_t;

extern QueueHandle_t g_state_queue;

extern QueueHandle_t g_command_queue;

void app_state_init(void);

void app_state_set(robot_state_t new_state);

robot_state_t app_state_get(void);
