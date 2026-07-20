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
    "<title>UnB Roomba600 - Painel Avançado</title>\n"
    "<link href='https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;600;800&display=swap' rel='stylesheet'>\n"
    "<style>\n"
    ":root {\n"
    "  --unb-green: #006633;\n"
    "  --unb-green-glow: rgba(0, 102, 51, 0.4);\n"
    "  --unb-blue: #003399;\n"
    "  --unb-blue-glow: rgba(0, 51, 153, 0.4);\n"
    "  --bg-dark: #070a13;\n"
    "  --card-bg: rgba(255, 255, 255, 0.03);\n"
    "  --card-border: rgba(255, 255, 255, 0.06);\n"
    "  --text-primary: #f3f4f6;\n"
    "  --text-secondary: #9ca3af;\n"
    "  --accent-gold: #ffd700;\n"
    "  --accent-red: #ef4444;\n"
    "}\n"
    "body {\n"
    "  font-family: 'Outfit', sans-serif;\n"
    "  background: radial-gradient(circle at 50% 0%, #0d2218 0%, var(--bg-dark) 70%);\n"
    "  color: var(--text-primary);\n"
    "  margin: 0;\n"
    "  padding: 24px;\n"
    "  min-height: 100vh;\n"
    "}\n"
    "h1, h2, h3 {\n"
    "  margin: 0 0 16px 0;\n"
    "  font-weight: 600;\n"
    "}\n"
    ".header {\n"
    "  display: flex;\n"
    "  justify-content: space-between;\n"
    "  align-items: center;\n"
    "  max-width: 1200px;\n"
    "  margin: 0 auto 30px auto;\n"
    "  border-bottom: 2px solid var(--unb-green);\n"
    "  padding-bottom: 12px;\n"
    "}\n"
    ".header h1 {\n"
    "  font-size: 1.8rem;\n"
    "  font-weight: 800;\n"
    "  background: linear-gradient(135deg, #00f2fe, #4facfe);\n"
    "  -webkit-background-clip: text;\n"
    "  -webkit-text-fill-color: transparent;\n"
    "}\n"
    ".header .badge {\n"
    "  background: linear-gradient(135deg, var(--unb-green), var(--unb-blue));\n"
    "  padding: 6px 12px;\n"
    "  border-radius: 20px;\n"
    "  font-size: 0.8rem;\n"
    "  font-weight: bold;\n"
    "  letter-spacing: 1px;\n"
    "  border: 1px solid rgba(255,255,255,0.1);\n"
    "}\n"
    ".dashboard-grid {\n"
    "  display: grid;\n"
    "  grid-template-columns: 320px 1fr 340px;\n"
    "  gap: 24px;\n"
    "  max-width: 1200px;\n"
    "  margin: 0 auto;\n"
    "}\n"
    "@media (max-width: 1024px) {\n"
    "  .dashboard-grid {\n"
    "    grid-template-columns: 1fr;\n"
    "  }\n"
    "}\n"
    ".card {\n"
    "  background: var(--card-bg);\n"
    "  border: 1px solid var(--card-border);\n"
    "  backdrop-filter: blur(12px);\n"
    "  border-radius: 16px;\n"
    "  padding: 20px;\n"
    "  box-shadow: 0 8px 32px 0 rgba(0, 0, 0, 0.4);\n"
    "  transition: all 0.3s ease;\n"
    "}\n"
    ".card:hover {\n"
    "  border-color: rgba(0, 102, 51, 0.3);\n"
    "  box-shadow: 0 8px 32px 0 rgba(0, 102, 51, 0.15);\n"
    "}\n"
    ".robot-container {\n"
    "  display: flex;\n"
    "  flex-direction: column;\n"
    "  align-items: center;\n"
    "  margin-top: 15px;\n"
    "}\n"
    ".robot-svg {\n"
    "  width: 180px;\n"
    "  height: 180px;\n"
    "  filter: drop-shadow(0 0 15px rgba(0,0,0,0.5));\n"
    "}\n"
    ".sensor-glow {\n"
    "  transition: fill 0.3s ease, stroke 0.3s ease, filter 0.3s ease;\n"
    "}\n"
    ".sensor-active-left {\n"
    "  stroke: #39ff14 !important;\n"
    "  filter: drop-shadow(0 0 8px #39ff14);\n"
    "}\n"
    ".sensor-active-right {\n"
    "  stroke: #39ff14 !important;\n"
    "  filter: drop-shadow(0 0 8px #39ff14);\n"
    "}\n"
    ".sensor-active-tilt {\n"
    "  fill: var(--accent-gold) !important;\n"
    "  filter: drop-shadow(0 0 8px var(--accent-gold));\n"
    "}\n"
    ".control-btns {\n"
    "  display: flex;\n"
    "  gap: 12px;\n"
    "  margin-top: 20px;\n"
    "  width: 100%;\n"
    "}\n"
    "button {\n"
    "  flex: 1;\n"
    "  padding: 12px 18px;\n"
    "  font-family: inherit;\n"
    "  font-size: 0.95rem;\n"
    "  font-weight: 600;\n"
    "  border: none;\n"
    "  border-radius: 10px;\n"
    "  cursor: pointer;\n"
    "  transition: all 0.2s ease;\n"
    "}\n"
    ".btn-start {\n"
    "  background: linear-gradient(135deg, #10b981, #059669);\n"
    "  color: white;\n"
    "  box-shadow: 0 4px 12px rgba(16, 185, 129, 0.2);\n"
    "}\n"
    ".btn-start:hover {\n"
    "  transform: translateY(-2px);\n"
    "  box-shadow: 0 6px 16px rgba(16, 185, 129, 0.4);\n"
    "}\n"
    ".btn-stop {\n"
    "  background: linear-gradient(135deg, #ef4444, #dc2626);\n"
    "  color: white;\n"
    "  box-shadow: 0 4px 12px rgba(239, 68, 68, 0.2);\n"
    "}\n"
    ".btn-stop:hover {\n"
    "  transform: translateY(-2px);\n"
    "  box-shadow: 0 6px 16px rgba(239, 68, 68, 0.4);\n"
    "}\n"
    ".simulator-panel {\n"
    "  display: flex;\n"
    "  flex-direction: column;\n"
    "  align-items: center;\n"
    "}\n"
    ".grid {\n"
    "  display: grid;\n"
    "  grid-template-columns: repeat(10, 32px);\n"
    "  grid-template-rows: repeat(10, 32px);\n"
    "  gap: 3px;\n"
    "  background: rgba(0, 0, 0, 0.4);\n"
    "  padding: 10px;\n"
    "  border-radius: 14px;\n"
    "  border: 1px solid rgba(255, 255, 255, 0.05);\n"
    "  box-shadow: inset 0 0 20px rgba(0,0,0,0.8);\n"
    "}\n"
    ".cell {\n"
    "  width: 32px;\n"
    "  height: 32px;\n"
    "  background: #151a24;\n"
    "  border-radius: 6px;\n"
    "  transition: background 0.3s ease, transform 0.3s ease;\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  justify-content: center;\n"
    "}\n"
    ".cell.visited {\n"
    "  background: linear-gradient(135deg, rgba(0, 51, 153, 0.6), rgba(0, 102, 51, 0.6));\n"
    "  box-shadow: 0 0 6px rgba(0, 102, 51, 0.4);\n"
    "}\n"
    ".cell.robot {\n"
    "  background: var(--accent-gold);\n"
    "  box-shadow: 0 0 15px var(--accent-gold);\n"
    "  transform: scale(1.08);\n"
    "  z-index: 10;\n"
    "  transition: transform 0.25s cubic-bezier(0.4, 0, 0.2, 1);\n"
    "}\n"
    ".robot-cell-icon {\n"
    "  width: 24px;\n"
    "  height: 24px;\n"
    "  fill: #111;\n"
    "}\n"
    ".battery-container {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 12px;\n"
    "  margin-top: 10px;\n"
    "}\n"
    ".battery-bar {\n"
    "  flex: 1;\n"
    "  height: 18px;\n"
    "  background: rgba(255,255,255,0.08);\n"
    "  border-radius: 9px;\n"
    "  overflow: hidden;\n"
    "  border: 1px solid rgba(255,255,255,0.05);\n"
    "}\n"
    ".battery-fill {\n"
    "  height: 100%;\n"
    "  background: linear-gradient(90deg, #10b981, #34d399);\n"
    "  width: 0%;\n"
    "  transition: width 0.5s ease;\n"
    "}\n"
    ".schedule-form {\n"
    "  display: flex;\n"
    "  flex-direction: column;\n"
    "  gap: 12px;\n"
    "  margin-top: 10px;\n"
    "}\n"
    ".schedule-form label {\n"
    "  font-size: 0.9rem;\n"
    "  color: var(--text-secondary);\n"
    "}\n"
    ".schedule-row {\n"
    "  display: flex;\n"
    "  justify-content: space-between;\n"
    "  align-items: center;\n"
    "  gap: 10px;\n"
    "}\n"
    "input[type='time'] {\n"
    "  background: rgba(255,255,255,0.05);\n"
    "  border: 1px solid rgba(255,255,255,0.1);\n"
    "  color: white;\n"
    "  padding: 6px 10px;\n"
    "  border-radius: 8px;\n"
    "  font-family: inherit;\n"
    "}\n"
    ".btn-save {\n"
    "  background: linear-gradient(135deg, var(--unb-green), var(--unb-blue));\n"
    "  color: white;\n"
    "  margin-top: 6px;\n"
    "  box-shadow: 0 4px 10px rgba(0, 102, 51, 0.2);\n"
    "}\n"
    ".btn-save:hover {\n"
    "  box-shadow: 0 6px 14px rgba(0, 102, 51, 0.4);\n"
    "  transform: translateY(-1px);\n"
    "}\n"
    "ul#history {\n"
    "  list-style: none;\n"
    "  padding: 0;\n"
    "  margin: 0;\n"
    "  max-height: 220px;\n"
    "  overflow-y: auto;\n"
    "}\n"
    "ul#history li {\n"
    "  padding: 10px 0;\n"
    "  border-bottom: 1px solid rgba(255,255,255,0.05);\n"
    "  font-size: 0.85rem;\n"
    "  color: var(--text-secondary);\n"
    "}\n"
    "ul#history li strong {\n"
    "  color: var(--text-primary);\n"
    "}\n"
    ".status-indicator {\n"
    "  display: flex;\n"
    "  align-items: center;\n"
    "  gap: 10px;\n"
    "  font-size: 1.1rem;\n"
    "  font-weight: 600;\n"
    "}\n"
    ".status-dot {\n"
    "  width: 12px;\n"
    "  height: 12px;\n"
    "  border-radius: 50%;\n"
    "  background: #ef4444;\n"
    "  box-shadow: 0 0 10px #ef4444;\n"
    "}\n"
    ".status-dot.active {\n"
    "  background: #10b981;\n"
    "  box-shadow: 0 0 10px #10b981;\n"
    "}\n"
    "::-webkit-scrollbar {\n"
    "  width: 6px;\n"
    "}\n"
    "::-webkit-scrollbar-track {\n"
    "  background: rgba(0,0,0,0.1);\n"
    "}\n"
    "::-webkit-scrollbar-thumb {\n"
    "  background: rgba(255,255,255,0.1);\n"
    "  border-radius: 3px;\n"
    "}\n"
    "</style>\n"
    "</head>\n"
    "<body>\n"
    "<div class='header'>\n"
    "  <h1>FSE - UnB Roomba 600</h1>\n"
    "  <div class='badge'>CAMPUS GAMA</div>\n"
    "</div>\n"
    "\n"
    "<div class='dashboard-grid'>\n"
    "  <div class='card'>\n"
    "    <h2>Percepção e Status</h2>\n"
    "    <div class='status-indicator'>\n"
    "      <span id='statusDot' class='status-dot'></span>\n"
    "      <span id='statusText'>Parado</span>\n"
    "    </div>\n"
    "    \n"
    "    <div class='robot-container'>\n"
    "      <svg class='robot-svg' viewBox='0 0 100 100'>\n"
    "        <circle cx='50' cy='50' r='45' fill='#1f2937' stroke='#374151' stroke-width='2'/>\n"
    "        <circle cx='50' cy='50' r='40' fill='#111827'/>\n"
    "        <path id='bumperLeft' class='sensor-glow' d='M15 30 A 42 42 0 0 1 50 8' fill='none' stroke='#4b5563' stroke-width='6' stroke-linecap='round'/>\n"
    "        <path id='bumperRight' class='sensor-glow' d='M50 8 A 42 42 0 0 1 85 30' fill='none' stroke='#4b5563' stroke-width='6' stroke-linecap='round'/>\n"
    "        <circle cx='50' cy='50' r='12' fill='#1f2937' stroke='#4b5563' stroke-width='1.5'/>\n"
    "        <circle id='centerLed' cx='50' cy='50' r='6' fill='#ef4444' class='sensor-glow'/>\n"
    "        <path id='tiltSensor' class='sensor-glow' d='M47 30 L53 30 L50 24 Z' fill='#4b5563'/>\n"
    "      </svg>\n"
    "    </div>\n"
    "    \n"
    "    <div style='margin-top: 15px; font-size: 0.85rem; color: var(--text-secondary); text-align: center;'>\n"
    "      Toque nos sensores físicos para ver os bumpers esquerdos/direitos e o indicador de inclinação acenderem em tempo real.\n"
    "    </div>\n"
    "\n"
    "    <div class='control-btns'>\n"
    "      <button id='btnStart' class='btn-start' onclick=\"sendControl('start')\">Iniciar</button>\n"
    "      <button id='btnStop' class='btn-stop' onclick=\"sendControl('stop')\">Parar</button>\n"
    "    </div>\n"
    "  </div>\n"
    "\n"
    "  <div class='card simulator-panel'>\n"
    "    <h2>Mapa de Cobertura Simulado</h2>\n"
    "    <div id='grid' class='grid'></div>\n"
    "    <div style='margin-top: 15px; font-size: 0.85rem; color: var(--text-secondary); text-align: center; max-width: 400px;'>\n"
    "      Visualização da varredura realizada. O robô vira para a direita ao colidir à esquerda e vira para a esquerda ao colidir à direita.\n"
    "    </div>\n"
    "  </div>\n"
    "\n"
    "  <div class='card' style='display: flex; flex-direction: column; gap: 20px;'>\n"
    "    <div>\n"
    "      <h2>Bateria Simulada</h2>\n"
    "      <div class='battery-container'>\n"
    "        <div class='battery-bar'><div id='batteryFill' class='battery-fill'></div></div>\n"
    "        <span id='batteryText' style='font-weight: 600;'>--</span>%\n"
    "      </div>\n"
    "    </div>\n"
    "\n"
    "    <div>\n"
    "      <h2>Agendamento Diário</h2>\n"
    "      <div class='schedule-form'>\n"
    "        <label><input type='checkbox' id='schedEnabled'> Ativar Agendamento</label>\n"
    "        <div class='schedule-row'>\n"
    "          <span>Início:</span>\n"
    "          <input type='time' id='schedStart'>\n"
    "        </div>\n"
    "        <div class='schedule-row'>\n"
    "          <span>Fim:</span>\n"
    "          <input type='time' id='schedStop'>\n"
    "        </div>\n"
    "        <button class='btn-save' onclick='saveSchedule()'>Salvar Agendamento</button>\n"
    "      </div>\n"
    "    </div>\n"
    "\n"
    "    <div>\n"
    "      <h2>Histórico de Eventos</h2>\n"
    "      <ul id='history'></ul>\n"
    "    </div>\n"
    "  </div>\n"
    "</div>\n"
    "\n"
    "<script>\n"
    "const EVENT_LABELS={start:'Iniciado',stop:'Parado',obstacle:'Obstáculo detectado',tilt:'Inclinação detectada',schedule:'Agendamento acionado',battery_low:'Bateria esgotada'};\n"
    "let schedEditing=false;\n"
    "\n"
    "function fmtTime(entry){\n"
    "  if(entry.real_time){return new Date(entry.ts*1000).toLocaleTimeString();}\n"
    "  return entry.ts+'s';\n"
    "}\n"
    "\n"
    "function render(state){\n"
    "  document.getElementById('statusDot').className = 'status-dot' + (state.running?' active':'');\n"
    "  document.getElementById('statusText').textContent = state.running ? 'Limpando...' : 'Parado';\n"
    "  document.getElementById('centerLed').setAttribute('fill', state.running ? '#10b981' : '#ef4444');\n"
    "  \n"
    "  document.getElementById('bumperLeft').className.baseVal = 'sensor-glow' + (state.obstacle_left?' sensor-active-left':'');\n"
    "  document.getElementById('bumperRight').className.baseVal = 'sensor-glow' + (state.obstacle_right?' sensor-active-right':'');\n"
    "  document.getElementById('tiltSensor').className.baseVal = 'sensor-glow' + (state.tilt?' sensor-active-tilt':'');\n"
    "\n"
    "  document.getElementById('batteryText').textContent = state.battery.toFixed(0);\n"
    "  const batFill = document.getElementById('batteryFill');\n"
    "  batFill.style.width = state.battery + '%';\n"
    "  if (state.battery < 20) {\n"
    "    batFill.style.background = 'linear-gradient(90deg, #ef4444, #f87171)';\n"
    "  } else {\n"
    "    batFill.style.background = 'linear-gradient(90deg, #10b981, #34d399)';\n"
    "  }\n"
    "\n"
    "  const gridEl = document.getElementById('grid');\n"
    "  if(gridEl.childElementCount !== state.grid.length){\n"
    "    gridEl.innerHTML = '';\n"
    "    for(let i=0; i<state.grid.length; i++){\n"
    "      const c = document.createElement('div');\n"
    "      c.className = 'cell';\n"
    "      gridEl.appendChild(c);\n"
    "    }\n"
    "  }\n"
    "  \n"
    "  const angles = [0, 90, 180, 270];\n"
    "  \n"
    "  for(let i=0; i<state.grid.length; i++){\n"
    "    const ch = state.grid[i];\n"
    "    const cell = gridEl.children[i];\n"
    "    if(ch === 'R'){\n"
    "      cell.className = 'cell robot';\n"
    "      cell.innerHTML = \"<svg class='robot-cell-icon' viewBox='0 0 24 24'><circle cx='12' cy='12' r='10' fill='#ffd700'/><path d='M12 5l-4 6h8z' fill='#000'/></svg>\";\n"
    "      const dirIndex = state.direction !== undefined ? state.direction : 0;\n"
    "      cell.style.transform = 'rotate(' + angles[dirIndex] + 'deg) scale(1.1)';\n"
    "    } else {\n"
    "      cell.innerHTML = '';\n"
    "      cell.style.transform = 'none';\n"
    "      cell.className = 'cell' + (ch === '#' ? ' visited' : '');\n"
    "    }\n"
    "  }\n"
    "\n"
    "  const histEl = document.getElementById('history');\n"
    "  histEl.innerHTML = '';\n"
    "  state.history.forEach(function(entry){\n"
    "    const li = document.createElement('li');\n"
    "    li.innerHTML = '<strong>' + fmtTime(entry) + '</strong> - ' + (EVENT_LABELS[entry.type] || entry.type);\n"
    "    histEl.appendChild(li);\n"
    "  });\n"
    "\n"
    "  if(!schedEditing){\n"
    "    document.getElementById('schedEnabled').checked = state.schedule.enabled;\n"
    "    document.getElementById('schedStart').value = state.schedule.start;\n"
    "    document.getElementById('schedStop').value = state.schedule.stop;\n"
    "  }\n"
    "}\n"
    "\n"
    "['schedEnabled','schedStart','schedStop'].forEach(function(id){\n"
    "  const el = document.getElementById(id);\n"
    "  el.addEventListener('focus',function(){schedEditing=true;});\n"
    "  el.addEventListener('blur',function(){schedEditing=false;});\n"
    "});\n"
    "\n"
    "function poll(){\n"
    "  fetch('/api/state').then(function(r){return r.json();}).then(render).catch(function(){});\n"
    "}\n"
    "\n"
    "function sendControl(action){\n"
    "  fetch('/api/control',{method:'POST',body:JSON.stringify({action:action})}).then(poll);\n"
    "}\n"
    "\n"
    "function saveSchedule(){\n"
    "  const body={enabled:document.getElementById('schedEnabled').checked,start:document.getElementById('schedStart').value,stop:document.getElementById('schedStop').value};\n"
    "  fetch('/api/schedule',{method:'POST',body:JSON.stringify(body)}).then(poll);\n"
    "}\n"
    "\n"
    "setInterval(poll,200);\n"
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
    cJSON_AddBoolToObject(root, "obstacle_left", sensors.obstacle_left);
    cJSON_AddBoolToObject(root, "obstacle_right", sensors.obstacle_right);
    cJSON_AddBoolToObject(root, "obstacle", sensors.obstacle_left || sensors.obstacle_right);
    cJSON_AddBoolToObject(root, "tilt", sensors.tilt);
    cJSON_AddNumberToObject(root, "direction", sim.direction);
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
