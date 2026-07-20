#pragma once

#include <stdbool.h>
#include <stdint.h>

#define ROBOT_SIM_GRID_SIZE 10
#define ROBOT_SIM_HISTORY_JSON_COUNT 10

typedef enum {
    ROBOT_SIM_EVENT_START,
    ROBOT_SIM_EVENT_STOP,
    ROBOT_SIM_EVENT_OBSTACLE,
    ROBOT_SIM_EVENT_TILT,
    ROBOT_SIM_EVENT_SCHEDULE,
    ROBOT_SIM_EVENT_BATTERY_LOW,
} robot_sim_event_type_t;

typedef struct {
    int64_t timestamp_s;
    bool is_real_time;
    robot_sim_event_type_t type;
} robot_sim_history_entry_t;

typedef struct {
    bool running;
    float battery_pct;
    int direction;
    char grid[ROBOT_SIM_GRID_SIZE * ROBOT_SIM_GRID_SIZE + 1];
    int history_count;
    robot_sim_history_entry_t history[ROBOT_SIM_HISTORY_JSON_COUNT];
} robot_sim_snapshot_t;

void robot_sim_init(void);

void robot_sim_task_start(void);

void robot_sim_start(void);
void robot_sim_stop(void);
bool robot_sim_is_running(void);

void robot_sim_log_event(robot_sim_event_type_t type);

void robot_sim_get_snapshot(robot_sim_snapshot_t *out);
