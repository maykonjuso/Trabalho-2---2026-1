#include "robot_sim.h"

#include <string.h>
#include <time.h>

#include "app_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "scheduler.h"

static const char *TAG = "robot_sim";

#define TICK_PERIOD_MS 1500
#define BATTERY_DRAIN_PER_TICK 0.5f
#define BATTERY_DRAIN_PER_TICK_TILT 1.0f
#define BATTERY_CHARGE_PER_TICK 1.0f
#define HISTORY_CAPACITY 30
#define REAL_TIME_EPOCH_THRESHOLD 1704067200LL

typedef enum { DIR_UP = 0, DIR_RIGHT = 1, DIR_DOWN = 2, DIR_LEFT = 3 } direction_t;

static SemaphoreHandle_t s_mutex;

static bool s_running = false;
static float s_battery_pct = 100.0f;
static uint8_t s_visited[ROBOT_SIM_GRID_SIZE][ROBOT_SIM_GRID_SIZE];
static int s_pos_row = ROBOT_SIM_GRID_SIZE / 2;
static int s_pos_col = ROBOT_SIM_GRID_SIZE / 2;
static direction_t s_dir = DIR_UP;

static robot_sim_history_entry_t s_history[HISTORY_CAPACITY];
static int s_history_write = 0;
static int s_history_count = 0;

static bool s_last_obstacle = false;
static bool s_last_tilt = false;

static void history_push_locked(robot_sim_event_type_t type) {
    int64_t now = (int64_t)time(NULL);
    s_history[s_history_write].timestamp_s = now;
    s_history[s_history_write].is_real_time = (now >= REAL_TIME_EPOCH_THRESHOLD);
    s_history[s_history_write].type = type;
    s_history_write = (s_history_write + 1) % HISTORY_CAPACITY;
    if (s_history_count < HISTORY_CAPACITY) {
        s_history_count++;
    }
}

void robot_sim_init(void) {
    s_mutex = xSemaphoreCreateMutex();
    memset(s_visited, 0, sizeof(s_visited));
    s_visited[s_pos_row][s_pos_col] = 1;
}

void robot_sim_log_event(robot_sim_event_type_t type) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    history_push_locked(type);
    xSemaphoreGive(s_mutex);
}

void robot_sim_start(void) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    if (!s_running) {
        s_running = true;
        history_push_locked(ROBOT_SIM_EVENT_START);
    }
    xSemaphoreGive(s_mutex);
    ESP_LOGI(TAG, "Iniciado.");
}

void robot_sim_stop(void) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    if (s_running) {
        s_running = false;
        history_push_locked(ROBOT_SIM_EVENT_STOP);
    }
    xSemaphoreGive(s_mutex);
    ESP_LOGI(TAG, "Parado.");
}

bool robot_sim_is_running(void) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool running = s_running;
    xSemaphoreGive(s_mutex);
    return running;
}

static bool in_bounds(int row, int col) {
    return row >= 0 && row < ROBOT_SIM_GRID_SIZE && col >= 0 && col < ROBOT_SIM_GRID_SIZE;
}

static void step_delta(direction_t dir, int *drow, int *dcol) {
    switch (dir) {
        case DIR_UP: *drow = -1; *dcol = 0; break;
        case DIR_DOWN: *drow = 1; *dcol = 0; break;
        case DIR_LEFT: *drow = 0; *dcol = -1; break;
        case DIR_RIGHT: default: *drow = 0; *dcol = 1; break;
    }
}

static void simulate_tick_locked(bool obstacle, bool tilt) {
    if (!s_running) {
        s_battery_pct += BATTERY_CHARGE_PER_TICK;
        if (s_battery_pct > 100.0f) {
            s_battery_pct = 100.0f;
        }
        return;
    }

    if (obstacle) {
        if (!s_last_obstacle) {
            history_push_locked(ROBOT_SIM_EVENT_OBSTACLE);
        }
        s_dir = (direction_t)((s_dir + 1) % 4);
    } else {
        if (tilt && !s_last_tilt) {
            history_push_locked(ROBOT_SIM_EVENT_TILT);
        }
        int drow, dcol;
        direction_t dir = s_dir;
        int next_row = s_pos_row, next_col = s_pos_col;
        for (int attempt = 0; attempt < 4; attempt++) {
            step_delta(dir, &drow, &dcol);
            next_row = s_pos_row + drow;
            next_col = s_pos_col + dcol;
            if (in_bounds(next_row, next_col)) {
                break;
            }
            dir = (direction_t)((dir + 1) % 4);
        }
        s_dir = dir;
        if (in_bounds(next_row, next_col)) {
            s_pos_row = next_row;
            s_pos_col = next_col;
        }
    }

    s_visited[s_pos_row][s_pos_col] = 1;

    s_battery_pct -= tilt ? BATTERY_DRAIN_PER_TICK_TILT : BATTERY_DRAIN_PER_TICK;
    if (s_battery_pct <= 0.0f) {
        s_battery_pct = 0.0f;
        s_running = false;
        history_push_locked(ROBOT_SIM_EVENT_BATTERY_LOW);
        ESP_LOGW(TAG, "Bateria simulada acabou -- parando.");
    }
}

void robot_sim_get_snapshot(robot_sim_snapshot_t *out) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    out->running = s_running;
    out->battery_pct = s_battery_pct;

    int idx = 0;
    for (int row = 0; row < ROBOT_SIM_GRID_SIZE; row++) {
        for (int col = 0; col < ROBOT_SIM_GRID_SIZE; col++) {
            char c = s_visited[row][col] ? '#' : '.';
            if (row == s_pos_row && col == s_pos_col) {
                c = 'R';
            }
            out->grid[idx++] = c;
        }
    }
    out->grid[idx] = '\0';

    int count = s_history_count < ROBOT_SIM_HISTORY_JSON_COUNT ? s_history_count : ROBOT_SIM_HISTORY_JSON_COUNT;
    out->history_count = count;
    for (int i = 0; i < count; i++) {
        int src = (s_history_write - 1 - i + HISTORY_CAPACITY) % HISTORY_CAPACITY;
        out->history[i] = s_history[src];
    }

    xSemaphoreGive(s_mutex);
}

static void robot_sim_task(void *arg) {
    (void)arg;

    for (;;) {
        robot_state_t state = app_state_get();

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        simulate_tick_locked(state.obstacle_maneuver, state.tilt_maneuver);
        xSemaphoreGive(s_mutex);

        s_last_obstacle = state.obstacle_maneuver;
        s_last_tilt = state.tilt_maneuver;

        scheduler_tick();

        vTaskDelay(pdMS_TO_TICKS(TICK_PERIOD_MS));
    }
}

void robot_sim_task_start(void) {
    xTaskCreate(robot_sim_task, "robot_sim_task", 3072, NULL, 4, NULL);
}
