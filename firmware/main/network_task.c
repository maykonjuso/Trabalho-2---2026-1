#include "network_task.h"

#include <string.h>
#include <stdio.h>

#include "app_state.h"
#include "cJSON.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "network_task";

#define TELEMETRY_PERIOD_MS 2000
#define RPC_REQUEST_PREFIX "v1/devices/me/rpc/request/"

static esp_mqtt_client_handle_t s_client;

static void publish_attributes_once(void) {
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "firmware_version", "1.0");
    cJSON_AddStringToObject(root, "board", "esp32-roomba600");
    char *payload = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(s_client, "v1/devices/me/attributes", payload, 0, 1, 0);
    cJSON_free(payload);
    cJSON_Delete(root);
}

static void handle_rpc(esp_mqtt_event_handle_t event) {
    char topic[80] = {0};
    int topic_len = event->topic_len < (int)sizeof(topic) - 1 ? event->topic_len : (int)sizeof(topic) - 1;
    memcpy(topic, event->topic, topic_len);

    if (strncmp(topic, RPC_REQUEST_PREFIX, strlen(RPC_REQUEST_PREFIX)) != 0) {
        return;
    }
    const char *request_id = topic + strlen(RPC_REQUEST_PREFIX);

    char payload[160] = {0};
    int payload_len = event->data_len < (int)sizeof(payload) - 1 ? event->data_len : (int)sizeof(payload) - 1;
    memcpy(payload, event->data, payload_len);

    cJSON *root = cJSON_Parse(payload);
    if (root != NULL) {
        cJSON *method = cJSON_GetObjectItem(root, "method");
        if (cJSON_IsString(method) && method->valuestring != NULL &&
            strcmp(method->valuestring, "identify") == 0) {
            robot_command_t cmd = ROBOT_CMD_IDENTIFY;
            xQueueSend(g_command_queue, &cmd, 0);
            ESP_LOGI(TAG, "RPC 'identify' recebido (request_id=%s)", request_id);
        }
        cJSON_Delete(root);
    }

    char response_topic[112];
    snprintf(response_topic, sizeof(response_topic), "v1/devices/me/rpc/response/%s", request_id);
    esp_mqtt_client_publish(s_client, response_topic, "{\"status\":\"ok\"}", 0, 1, 0);
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    (void)handler_args;
    (void)base;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch (event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado ao broker MQTT do Thingsboard.");
            esp_mqtt_client_subscribe(s_client, RPC_REQUEST_PREFIX "+", 0);
            publish_attributes_once();
            break;
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Desconectado do broker MQTT.");
            break;
        case MQTT_EVENT_DATA:
            handle_rpc(event);
            break;
        default:
            break;
    }
}

static void telemetry_task(void *arg) {
    (void)arg;
    for (;;) {
        robot_state_t state = app_state_get();

        cJSON *root = cJSON_CreateObject();
        cJSON_AddBoolToObject(root, "obstacle_left", state.obstacle_left);
        cJSON_AddBoolToObject(root, "obstacle_right", state.obstacle_right);
        cJSON_AddBoolToObject(root, "obstacle", state.obstacle_left || state.obstacle_right);
        cJSON_AddBoolToObject(root, "tilt", state.tilt);
        char *payload = cJSON_PrintUnformatted(root);

        esp_mqtt_client_publish(s_client, "v1/devices/me/telemetry", payload, 0, 0, 0);

        cJSON_free(payload);
        cJSON_Delete(root);

        vTaskDelay(pdMS_TO_TICKS(TELEMETRY_PERIOD_MS));
    }
}

void network_task_start(void) {
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = CONFIG_THINGSBOARD_MQTT_URI,
        .credentials.username = CONFIG_THINGSBOARD_ACCESS_TOKEN,
    };

    s_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);

    xTaskCreate(telemetry_task, "telemetry_task", 3072, NULL, 4, NULL);
}
