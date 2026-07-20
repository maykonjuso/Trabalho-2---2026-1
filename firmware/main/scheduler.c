#include "scheduler.h"

#include <string.h>
#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "robot_sim.h"

static const char *TAG = "scheduler";

#define NVS_NAMESPACE "schedule_cfg"
#define REAL_TIME_EPOCH_THRESHOLD 1704067200LL

static SemaphoreHandle_t s_mutex;
static schedule_config_t s_config = {0};
static int s_last_triggered_minute = -1;

static void load_from_nvs(void) {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        return;
    }
    uint8_t enabled = 0, start_h = 0, start_m = 0, stop_h = 0, stop_m = 0;
    nvs_get_u8(handle, "enabled", &enabled);
    nvs_get_u8(handle, "start_h", &start_h);
    nvs_get_u8(handle, "start_m", &start_m);
    nvs_get_u8(handle, "stop_h", &stop_h);
    nvs_get_u8(handle, "stop_m", &stop_m);
    nvs_close(handle);

    s_config.enabled = enabled != 0;
    s_config.start_hour = start_h;
    s_config.start_min = start_m;
    s_config.stop_hour = stop_h;
    s_config.stop_min = stop_m;
}

static void save_to_nvs(void) {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao abrir NVS para escrita");
        return;
    }
    nvs_set_u8(handle, "enabled", s_config.enabled ? 1 : 0);
    nvs_set_u8(handle, "start_h", (uint8_t)s_config.start_hour);
    nvs_set_u8(handle, "start_m", (uint8_t)s_config.start_min);
    nvs_set_u8(handle, "stop_h", (uint8_t)s_config.stop_hour);
    nvs_set_u8(handle, "stop_m", (uint8_t)s_config.stop_min);
    nvs_commit(handle);
    nvs_close(handle);
}

void scheduler_init(void) {
    s_mutex = xSemaphoreCreateMutex();
    load_from_nvs();

    esp_sntp_config_t sntp_config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&sntp_config);
    ESP_LOGI(TAG, "Sincronizacao de hora (SNTP) iniciada.");
}

schedule_config_t scheduler_get(void) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    schedule_config_t copy = s_config;
    xSemaphoreGive(s_mutex);
    return copy;
}

void scheduler_set(const schedule_config_t *config) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_config = *config;
    save_to_nvs();
    xSemaphoreGive(s_mutex);
    robot_sim_log_event(ROBOT_SIM_EVENT_SCHEDULE);
}

void scheduler_tick(void) {
    time_t now = time(NULL);
    if (now < REAL_TIME_EPOCH_THRESHOLD) {
        return;
    }

    struct tm tm_now;
    localtime_r(&now, &tm_now);
    int current_minute_of_day = tm_now.tm_hour * 60 + tm_now.tm_min;

    if (current_minute_of_day == s_last_triggered_minute) {
        return;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    schedule_config_t config = s_config;
    xSemaphoreGive(s_mutex);

    if (!config.enabled) {
        return;
    }

    int start_minute = config.start_hour * 60 + config.start_min;
    int stop_minute = config.stop_hour * 60 + config.stop_min;

    if (current_minute_of_day == start_minute && !robot_sim_is_running()) {
        s_last_triggered_minute = current_minute_of_day;
        robot_sim_start();
        robot_sim_log_event(ROBOT_SIM_EVENT_SCHEDULE);
    } else if (current_minute_of_day == stop_minute && robot_sim_is_running()) {
        s_last_triggered_minute = current_minute_of_day;
        robot_sim_stop();
        robot_sim_log_event(ROBOT_SIM_EVENT_SCHEDULE);
    }
}
