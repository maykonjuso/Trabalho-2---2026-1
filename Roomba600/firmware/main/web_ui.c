#include "web_ui.h"

#include <stdio.h>
#include <string.h>

#include "app_state.h"
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "robot_sim.h"
#include "scheduler.h"

static const char *TAG = "web_ui";

static const char *EVENT_NAMES[] = {
    [ROBOT_SIM_EVENT_START] = "start",
    [ROBOT_SIM_EVENT_STOP] = "stop",
    [ROBOT_SIM_EVENT_OBSTACLE] = "obstacle",
    [ROBOT_SIM_EVENT_TILT] = "tilt",
    [ROBOT_SIM_EVENT_SCHEDULE] = "schedule",
    [ROBOT_SIM_EVENT_BATTERY_LOW] = "battery_low",
};

static const char *HTML_PAGE =
    "<!DOCTYPE html>\n"
    "<html lang='pt-br'>\n"
    "<head>\n"
    "<meta charset='utf-8'>\n"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>\n"
    "<title>Roomba600 - Painel</title>\n"
    "<style>\n"
    "body{font-family:sans-serif;background:#111;color:#eee;margin:0;padding:16px;}\n"
    "h1{font-size:1.2rem;} h3{margin:4px 0;}\n"
    ".card{background:#1c1c1c;border-radius:8px;padding:12px;margin-bottom:12px;max-width:420px;}\n"
    ".dot{display:inline-block;width:14px;height:14px;border-radius:50%;margin-right:6px;background:#444;}\n"
    ".dot.on.obstacle{background:#eee;} .dot.on.tilt{background:#fc3;}\n"
    "button{padding:10px 18px;font-size:1rem;border:none;border-radius:6px;margin-right:8px;cursor:pointer;}\n"
    "#btnStart{background:#2a7;color:#fff;} #btnStop{background:#a33;color:#fff;}\n"
    ".grid{display:grid;grid-template-columns:repeat(10,20px);grid-template-rows:repeat(10,20px);gap:2px;}\n"
    ".cell{width:20px;height:20px;background:#333;border-radius:2px;}\n"
    ".cell.visited{background:#357;} .cell.robot{background:#fc3;}\n"
    ".battery-bar{height:14px;background:#333;border-radius:7px;overflow:hidden;max-width:200px;}\n"
    ".battery-fill{height:100%;background:#2a7;width:0%;}\n"
    "ul#history{list-style:none;padding:0;margin:0;max-height:200px;overflow-y:auto;}\n"
    "ul#history li{padding:4px 0;border-bottom:1px solid #333;font-size:0.9rem;}\n"
    ".note{font-size:0.8rem;color:#999;margin-bottom:8px;}\n"
    "</style>\n"
    "</head>\n"
    "<body>\n"
    "<h1>Roomba600 - Painel de Controle</h1>\n"
    "<div class='card'>\n"
    "<div><span id='dotObstacle' class='dot'></span>Obstaculo</div>\n"
    "<div><span id='dotTilt' class='dot'></span>Inclinacao / vibracao</div>\n"
    "</div>\n"
    "<div class='card'>\n"
    "<button id='btnStart' onclick=\"sendControl('start')\">Start</button>\n"
    "<button id='btnStop' onclick=\"sendControl('stop')\">Stop</button>\n"
    "<span id='statusText'></span>\n"
    "</div>\n"
    "<div class='card'>\n"
    "<div>Bateria simulada: <span id='batteryText'>--</span>%</div>\n"
    "<div class='battery-bar'><div id='batteryFill' class='battery-fill'></div></div>\n"
    "</div>\n"
    "<div class='card'>\n"
    "<div class='note'>Mapa de cobertura SIMULADO: o prototipo nao tem motores/encoders, entao isto nao e a posicao real do robo, so uma visualizacao do estado start/stop/desvio.</div>\n"
    "<div id='grid' class='grid'></div>\n"
    "</div>\n"
    "<div class='card'>\n"
    "<h3>Agendamento diario</h3>\n"
    "<label><input type='checkbox' id='schedEnabled'> Ativado</label><br>\n"
    "Inicio: <input type='time' id='schedStart'>\n"
    "Fim: <input type='time' id='schedStop'>\n"
    "<button onclick='saveSchedule()'>Salvar</button>\n"
    "</div>\n"
    "<div class='card'>\n"
    "<h3>Historico</h3>\n"
    "<ul id='history'></ul>\n"
    "</div>\n"
    "<script>\n"
    "const EVENT_LABELS={start:'Start',stop:'Stop',obstacle:'Obstaculo detectado',tilt:'Inclinacao/vibracao detectada',schedule:'Agendamento',battery_low:'Bateria acabou'};\n"
    "let schedEditing=false;\n"
    "function fmtTime(entry){\n"
    "  if(entry.real_time){return new Date(entry.ts*1000).toLocaleTimeString();}\n"
    "  return entry.ts+'s desde o boot';\n"
    "}\n"
    "function render(state){\n"
    "  document.getElementById('dotObstacle').className='dot'+(state.obstacle?' on obstacle':'');\n"
    "  document.getElementById('dotTilt').className='dot'+(state.tilt?' on tilt':'');\n"
    "  document.getElementById('statusText').textContent=state.running?' Rodando':' Parado';\n"
    "  document.getElementById('batteryText').textContent=state.battery.toFixed(0);\n"
    "  document.getElementById('batteryFill').style.width=state.battery+'%';\n"
    "  const gridEl=document.getElementById('grid');\n"
    "  if(gridEl.childElementCount!==state.grid.length){\n"
    "    gridEl.innerHTML='';\n"
    "    for(let i=0;i<state.grid.length;i++){\n"
    "      const c=document.createElement('div'); c.className='cell'; gridEl.appendChild(c);\n"
    "    }\n"
    "  }\n"
    "  for(let i=0;i<state.grid.length;i++){\n"
    "    const ch=state.grid[i]; const cell=gridEl.children[i];\n"
    "    cell.className='cell'+(ch==='R'?' robot':(ch==='#'?' visited':''));\n"
    "  }\n"
    "  const histEl=document.getElementById('history'); histEl.innerHTML='';\n"
    "  state.history.forEach(function(entry){\n"
    "    const li=document.createElement('li');\n"
    "    li.textContent=fmtTime(entry)+' - '+(EVENT_LABELS[entry.type]||entry.type);\n"
    "    histEl.appendChild(li);\n"
    "  });\n"
    "  if(!schedEditing){\n"
    "    document.getElementById('schedEnabled').checked=state.schedule.enabled;\n"
    "    document.getElementById('schedStart').value=state.schedule.start;\n"
    "    document.getElementById('schedStop').value=state.schedule.stop;\n"
    "  }\n"
    "}\n"
    "['schedEnabled','schedStart','schedStop'].forEach(function(id){\n"
    "  const el=document.getElementById(id);\n"
    "  el.addEventListener('focus',function(){schedEditing=true;});\n"
    "  el.addEventListener('blur',function(){schedEditing=false;});\n"
    "});\n"
    "function poll(){fetch('/api/state').then(function(r){return r.json();}).then(render).catch(function(){});}\n"
    "function sendControl(action){fetch('/api/control',{method:'POST',body:JSON.stringify({action:action})}).then(poll);}\n"
    "function saveSchedule(){\n"
    "  const body={enabled:document.getElementById('schedEnabled').checked,start:document.getElementById('schedStart').value,stop:document.getElementById('schedStop').value};\n"
    "  fetch('/api/schedule',{method:'POST',body:JSON.stringify(body)}).then(poll);\n"
    "}\n"
    "setInterval(poll,1000);\n"
    "poll();\n"
    "</script>\n"
    "</body>\n"
    "</html>\n";

static esp_err_t root_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_PAGE, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static void format_hhmm(int hour, int min, char *out, size_t out_size) {
    snprintf(out, out_size, "%02d:%02d", hour, min);
}

static bool parse_hhmm(const char *text, int *hour, int *min) {
    if (text == NULL || strlen(text) < 5) {
        return false;
    }
    int h, m;
    if (sscanf(text, "%d:%d", &h, &m) != 2) {
        return false;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) {
        return false;
    }
    *hour = h;
    *min = m;
    return true;
}

static esp_err_t api_state_get_handler(httpd_req_t *req) {
    robot_state_t sensors = app_state_get();
    robot_sim_snapshot_t sim;
    robot_sim_get_snapshot(&sim);
    schedule_config_t schedule = scheduler_get();

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "obstacle", sensors.obstacle);
    cJSON_AddBoolToObject(root, "tilt", sensors.tilt);
    cJSON_AddBoolToObject(root, "running", sim.running);
    cJSON_AddNumberToObject(root, "battery", sim.battery_pct);
    cJSON_AddStringToObject(root, "grid", sim.grid);
    cJSON_AddNumberToObject(root, "grid_size", ROBOT_SIM_GRID_SIZE);

    cJSON *history = cJSON_CreateArray();
    for (int i = 0; i < sim.history_count; i++) {
        cJSON *entry = cJSON_CreateObject();
        cJSON_AddNumberToObject(entry, "ts", (double)sim.history[i].timestamp_s);
        cJSON_AddBoolToObject(entry, "real_time", sim.history[i].is_real_time);
        cJSON_AddStringToObject(entry, "type", EVENT_NAMES[sim.history[i].type]);
        cJSON_AddItemToArray(history, entry);
    }
    cJSON_AddItemToObject(root, "history", history);

    cJSON *sched_json = cJSON_CreateObject();
    cJSON_AddBoolToObject(sched_json, "enabled", schedule.enabled);
    char start_buf[6], stop_buf[6];
    format_hhmm(schedule.start_hour, schedule.start_min, start_buf, sizeof(start_buf));
    format_hhmm(schedule.stop_hour, schedule.stop_min, stop_buf, sizeof(stop_buf));
    cJSON_AddStringToObject(sched_json, "start", start_buf);
    cJSON_AddStringToObject(sched_json, "stop", stop_buf);
    cJSON_AddItemToObject(root, "schedule", sched_json);

    char *payload = cJSON_PrintUnformatted(root);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, payload, HTTPD_RESP_USE_STRLEN);
    cJSON_free(payload);
    cJSON_Delete(root);
    return ESP_OK;
}

static esp_err_t read_request_body(httpd_req_t *req, char *buf, size_t buf_size) {
    size_t recv_size = req->content_len < buf_size - 1 ? req->content_len : buf_size - 1;
    int len = httpd_req_recv(req, buf, recv_size);
    if (len <= 0) {
        return ESP_FAIL;
    }
    buf[len] = '\0';
    return ESP_OK;
}

static esp_err_t api_control_post_handler(httpd_req_t *req) {
    char body[128];
    if (read_request_body(req, body, sizeof(body)) != ESP_OK) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(body);
    if (root != NULL) {
        cJSON *action = cJSON_GetObjectItem(root, "action");
        if (cJSON_IsString(action) && action->valuestring != NULL) {
            if (strcmp(action->valuestring, "start") == 0) {
                robot_sim_start();
            } else if (strcmp(action->valuestring, "stop") == 0) {
                robot_sim_stop();
            }
        }
        cJSON_Delete(root);
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"status\":\"ok\"}", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static esp_err_t api_schedule_post_handler(httpd_req_t *req) {
    char body[160];
    if (read_request_body(req, body, sizeof(body)) != ESP_OK) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(body);
    if (root != NULL) {
        cJSON *enabled = cJSON_GetObjectItem(root, "enabled");
        cJSON *start = cJSON_GetObjectItem(root, "start");
        cJSON *stop = cJSON_GetObjectItem(root, "stop");

        schedule_config_t config = scheduler_get();
        config.enabled = cJSON_IsTrue(enabled);
        if (cJSON_IsString(start)) {
            parse_hhmm(start->valuestring, &config.start_hour, &config.start_min);
        }
        if (cJSON_IsString(stop)) {
            parse_hhmm(stop->valuestring, &config.stop_hour, &config.stop_min);
        }
        scheduler_set(&config);
        cJSON_Delete(root);
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"status\":\"ok\"}", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

void web_ui_start(void) {
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;

    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao iniciar o servidor HTTP do painel.");
        return;
    }

    httpd_uri_t root_uri = {.uri = "/", .method = HTTP_GET, .handler = root_get_handler};
    httpd_uri_t state_uri = {.uri = "/api/state", .method = HTTP_GET, .handler = api_state_get_handler};
    httpd_uri_t control_uri = {.uri = "/api/control", .method = HTTP_POST, .handler = api_control_post_handler};
    httpd_uri_t schedule_uri = {.uri = "/api/schedule", .method = HTTP_POST, .handler = api_schedule_post_handler};

    httpd_register_uri_handler(server, &root_uri);
    httpd_register_uri_handler(server, &state_uri);
    httpd_register_uri_handler(server, &control_uri);
    httpd_register_uri_handler(server, &schedule_uri);

    ESP_LOGI(TAG, "Painel de controle disponivel em http://<IP-da-ESP32>/");
}
