#include "nvs_flash.h"
#include "esp_log.h"

#include "app_state.h"
#include "sensors_task.h"
#include "actuators_task.h"
#include "wifi_provisioning.h"
#include "network_task.h"
#include "robot_sim.h"
#include "scheduler.h"
#include "web_ui.h"

static const char *TAG = "main";

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    app_state_init();
    robot_sim_init();

    sensors_task_start();
    actuators_task_start();

    ESP_LOGI(TAG, "Conectando ao WiFi (ou entrando em modo de configuracao)...");
    wifi_provisioning_connect();

    scheduler_init();
    robot_sim_task_start();
    web_ui_start();

    ESP_LOGI(TAG, "Iniciando cliente MQTT/Thingsboard...");
    network_task_start();
}
