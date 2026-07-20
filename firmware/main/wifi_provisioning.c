#include "wifi_provisioning.h"

#include <string.h>
#include <stdlib.h>

#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "sdkconfig.h"

static const char *TAG = "wifi_prov";

#define NVS_NAMESPACE "wifi_cfg"
#define STA_CONNECT_TIMEOUT_MS 15000
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

static const char *HTML_FORM =
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>Configurar WiFi - Roomba600</title></head><body>"
    "<h2>Configurar WiFi do Roomba600</h2>"
    "<form method='POST' action='/save'>"
    "SSID:<br><input type='text' name='ssid' maxlength='31'><br>"
    "Senha:<br><input type='password' name='pass' maxlength='63'><br><br>"
    "<input type='submit' value='Salvar e reiniciar'>"
    "</form></body></html>";

static bool nvs_read_credentials(char *ssid, size_t ssid_size, char *pass, size_t pass_size) {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    size_t ssid_len = ssid_size;
    size_t pass_len = pass_size;
    esp_err_t err_ssid = nvs_get_str(handle, "ssid", ssid, &ssid_len);
    esp_err_t err_pass = nvs_get_str(handle, "pass", pass, &pass_len);
    nvs_close(handle);
    return (err_ssid == ESP_OK && err_pass == ESP_OK && ssid[0] != '\0');
}

static void nvs_write_credentials(const char *ssid, const char *pass) {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao abrir NVS para escrita");
        return;
    }
    nvs_set_str(handle, "ssid", ssid);
    nvs_set_str(handle, "pass", pass);
    nvs_commit(handle);
    nvs_close(handle);
}

#define STA_MAX_RETRY 5

static EventGroupHandle_t s_wifi_event_group;
static int s_retry_count;

static void sta_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_count < STA_MAX_RETRY) {
            s_retry_count++;
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        s_retry_count = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static bool try_connect_sta(const char *ssid, const char *pass) {
    s_retry_count = 0;
    s_wifi_event_group = xEventGroupCreate();

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &sta_event_handler, NULL, &instance_any_id);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &sta_event_handler, NULL, &instance_got_ip);

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password) - 1);

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                            pdFALSE, pdFALSE, pdMS_TO_TICKS(STA_CONNECT_TIMEOUT_MS));

    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, instance_any_id);
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, instance_got_ip);
    vEventGroupDelete(s_wifi_event_group);

    return (bits & WIFI_CONNECTED_BIT) != 0;
}

static void url_decode(const char *src, char *dst, size_t dst_size) {
    size_t di = 0;
    for (size_t si = 0; src[si] != '\0' && di + 1 < dst_size; si++) {
        char c = src[si];
        if (c == '+') {
            dst[di++] = ' ';
        } else if (c == '%' && src[si + 1] != '\0' && src[si + 2] != '\0') {
            char hex[3] = {src[si + 1], src[si + 2], '\0'};
            dst[di++] = (char)strtol(hex, NULL, 16);
            si += 2;
        } else {
            dst[di++] = c;
        }
    }
    dst[di] = '\0';
}

static bool parse_form_field(const char *body, const char *key, char *out, size_t out_size) {
    size_t key_len = strlen(key);
    const char *p = body;
    while (p != NULL) {
        if (strncmp(p, key, key_len) == 0 && p[key_len] == '=') {
            const char *value_start = p + key_len + 1;
            const char *value_end = strchr(value_start, '&');
            size_t value_len = value_end ? (size_t)(value_end - value_start) : strlen(value_start);

            char raw[128];
            if (value_len >= sizeof(raw)) {
                value_len = sizeof(raw) - 1;
            }
            memcpy(raw, value_start, value_len);
            raw[value_len] = '\0';
            url_decode(raw, out, out_size);
            return true;
        }
        p = strchr(p, '&');
        if (p != NULL) {
            p++;
        }
    }
    return false;
}

static esp_err_t root_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_FORM, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static esp_err_t save_post_handler(httpd_req_t *req) {
    char body[160];
    size_t recv_size = req->content_len < sizeof(body) - 1 ? req->content_len : sizeof(body) - 1;
    int len = httpd_req_recv(req, body, recv_size);
    if (len <= 0) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    body[len] = '\0';

    char ssid[33] = {0};
    char pass[65] = {0};
    parse_form_field(body, "ssid", ssid, sizeof(ssid));
    parse_form_field(body, "pass", pass, sizeof(pass));

    nvs_write_credentials(ssid, pass);

    const char *resp = "<html><body><h3>Salvo! Reiniciando...</h3></body></html>";
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);

    ESP_LOGI(TAG, "Novas credenciais salvas, reiniciando...");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

static void start_provisioning_server(void) {
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t root_uri = {.uri = "/", .method = HTTP_GET, .handler = root_get_handler};
        httpd_uri_t save_uri = {.uri = "/save", .method = HTTP_POST, .handler = save_post_handler};
        httpd_register_uri_handler(server, &root_uri);
        httpd_register_uri_handler(server, &save_uri);
    }
}

static void start_provisioning_ap(void) {
    wifi_config_t ap_config = {0};
    strncpy((char *)ap_config.ap.ssid, CONFIG_WIFI_PROVISIONING_AP_SSID, sizeof(ap_config.ap.ssid) - 1);
    ap_config.ap.ssid_len = strlen(CONFIG_WIFI_PROVISIONING_AP_SSID);
    strncpy((char *)ap_config.ap.password, CONFIG_WIFI_PROVISIONING_AP_PASSWORD, sizeof(ap_config.ap.password) - 1);
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap_config.ap.channel = 1;

    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    esp_wifi_start();

    start_provisioning_server();

    ESP_LOGI(TAG, "Modo de configuracao: conecte na rede '%s' e acesse http://192.168.4.1",
             CONFIG_WIFI_PROVISIONING_AP_SSID);
}

void wifi_provisioning_connect(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&init_cfg);

    char ssid[33] = {0};
    char pass[65] = {0};
    bool has_creds = nvs_read_credentials(ssid, sizeof(ssid), pass, sizeof(pass));

    if (has_creds) {
        ESP_LOGI(TAG, "Credenciais encontradas na NVS, tentando conectar em '%s'...", ssid);
        if (try_connect_sta(ssid, pass)) {
            ESP_LOGI(TAG, "Conectado ao WiFi.");
            return;
        }
        ESP_LOGW(TAG, "Falha ao conectar com as credenciais salvas.");
        esp_wifi_stop();
    } else {
        ESP_LOGI(TAG, "Nenhuma credencial salva na NVS.");
    }

    ESP_LOGI(TAG, "Entrando em modo de configuracao (SoftAP)...");
    start_provisioning_ap();

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
