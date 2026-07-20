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

#define TICK_PERIOD_MS 1000
#define LOOP_PERIOD_MS 50
#define TICKS_PER_STEP (TICK_PERIOD_MS / LOOP_PERIOD_MS)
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

void robot_sim_get_snapshot(robot_sim_snapshot_t *out) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    out->running = s_running;
    out->battery_pct = s_battery_pct;
    out->direction = (int)s_dir;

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
    int ticks_since_last_move = 0;
    bool last_obs_left = false;
    bool last_obs_right = false;
    bool last_tilt = false;

    for (;;) {
        robot_state_t state = app_state_get();
        xSemaphoreTake(s_mutex, portMAX_DELAY);

        if (!s_running) {
            ticks_since_last_move++;
            if (ticks_since_last_move >= TICKS_PER_STEP) {
                ticks_since_last_move = 0;
                s_battery_pct += BATTERY_CHARGE_PER_TICK;
                if (s_battery_pct > 100.0f) {
                    s_battery_pct = 100.0f;
                }
            }
            xSemaphoreGive(s_mutex);
            vTaskDelay(pdMS_TO_TICKS(LOOP_PERIOD_MS));
            continue;
        }

        // 1. Detectar transição de obstáculos (borda de subida / nova detecção)
        bool new_left = state.obstacle_left && !last_obs_left;
        bool new_right = state.obstacle_right && !last_obs_right;
        bool has_any_obstacle = state.obstacle_left || state.obstacle_right;

        if (new_left || new_right) {
            history_push_locked(ROBOT_SIM_EVENT_OBSTACLE);
            if (new_left) {
                s_dir = (direction_t)((s_dir + 1) % 4); // Vira à direita
            } else {
                s_dir = (direction_t)((s_dir + 3) % 4); // Vira à esquerda
            }
            ticks_since_last_move = 0; // Reseta progresso de movimento
        }

        // 2. Detectar transição do Tilt
        if (state.tilt && !last_tilt) {
            history_push_locked(ROBOT_SIM_EVENT_TILT);
            ticks_since_last_move = 0;
        }

        // 3. Movimento para frente
        ticks_since_last_move++;
        if (ticks_since_last_move >= TICKS_PER_STEP) {
            ticks_since_last_move = 0;

            if (!has_any_obstacle) {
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
                s_visited[s_pos_row][s_pos_col] = 1;
            }

            s_battery_pct -= state.tilt ? BATTERY_DRAIN_PER_TICK_TILT : BATTERY_DRAIN_PER_TICK;
            if (s_battery_pct <= 0.0f) {
                s_battery_pct = 0.0f;
                s_running = false;
                history_push_locked(ROBOT_SIM_EVENT_BATTERY_LOW);
                ESP_LOGW(TAG, "Bateria simulada acabou -- parando.");
            }
        }

        last_obs_left = state.obstacle_left;
        last_obs_right = state.obstacle_right;
        last_tilt = state.tilt;

        xSemaphoreGive(s_mutex);

        // O scheduler_tick roda a cada passo de 1 segundo (TICKS_PER_STEP loops)
        static int sched_cnt = 0;
        sched_cnt++;
        if (sched_cnt >= TICKS_PER_STEP) {
            sched_cnt = 0;
            scheduler_tick();
        }

        vTaskDelay(pdMS_TO_TICKS(LOOP_PERIOD_MS));
    }
}

void robot_sim_task_start(void) {
    xTaskCreate(robot_sim_task, "robot_sim_task", 3072, NULL, 4, NULL);
}
