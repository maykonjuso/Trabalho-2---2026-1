#pragma once

#include <stdbool.h>

typedef struct {
    bool enabled;
    int start_hour, start_min;
    int stop_hour, stop_min;
} schedule_config_t;

void scheduler_init(void);

void scheduler_tick(void);

schedule_config_t scheduler_get(void);

void scheduler_set(const schedule_config_t *config);
