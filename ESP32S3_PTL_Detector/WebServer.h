#pragma once

// Browser page, preview endpoints, and live controls.

static esp_err_t handleRoot(httpd_req_t* req) {

static const char HTML[] PROGMEM = R"rawliteral(

<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">

<title>ESP32-S3 PTL Detector v3.3</title>

<style>

*{box-sizing:border-box}

body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:14px}

.wrap{max-width:980px;margin:auto;display:grid;grid-template-columns:1.25fr 1fr;gap:16px}

@media(max-width:760px){.wrap{grid-template-columns:1fr}}

.card{background:#1e293b;border:1px solid #334155;border-radius:12px;padding:14px}

h2{margin:0 0 10px;font-size:18px}

h3{margin:12px 0 8px;font-size:14px;color:#94a3b8;text-transform:uppercase;letter-spacing:.05em}

.preview{position:relative;overflow:hidden;border-radius:8px;border:2px solid #475569;background:#000}
#cam{width:100%;height:auto;aspect-ratio:480/320;display:block}
.overlays{position:absolute;inset:0;pointer-events:none}
.guide{position:absolute;top:0;bottom:0;left:50%;width:1%;transform:translateX(-50%);background:#ff00ff}
.match{position:absolute;border:2px solid}
#labelBox{border-color:cyan}
#letterBox{border-color:lime}

.badge{margin-top:10px;padding:10px 14px;border-radius:8px;font-size:20px;font-weight:700;text-align:center;background:#0f172a}

.badge.active{background:#15803d;color:#fff}

.badge.stopped{background:#7f1d1d;color:#fecaca}

.diag{margin-top:8px;font-family:monospace;font-size:12px;color:#cbd5e1;background:#0f172a;padding:8px;border-radius:6px}

.leds{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;margin-top:10px}

.led{padding:8px 4px;border-radius:6px;text-align:center;font-size:12px;font-weight:700;background:#0f172a;border:1px solid #334155}

.led.on{background:#16a34a;border-color:#4ade80;color:#fff}

.row{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:7px 0;font-size:13px}

.row label{flex:1}

.row input[type=range]{width:130px}

.val{width:34px;text-align:right;font-family:monospace;color:#38bdf8}

.btns{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}

button{padding:7px 11px;border:none;border-radius:6px;background:#2563eb;color:#fff;font-size:13px;cursor:pointer}

button.alt{background:#475569}

button.on{background:#16a34a}

button.stop{background:#dc2626;width:100%;padding:10px;font-size:15px;font-weight:700;margin-bottom:8px}

button.start{background:#16a34a;width:100%;padding:10px;font-size:15px;font-weight:700;margin-bottom:8px}

</style></head><body>

<div class="wrap">

<div class="card">

<h2>Live Camera · 480×320</h2>
<p>Place PTL No on the left and the colored letter in the same row on the right.</p>

<div class="preview">
<img id="cam" width="480" height="320" alt="Live camera preview">
<div class="overlays" id="overlays" hidden aria-hidden="true">
<div class="guide"></div>
<div class="match" id="labelBox" hidden></div>
<div class="match" id="letterBox" hidden></div>
</div>
</div>

<div id="badge" class="badge">Connecting...</div>

<div class="leds" id="leds"></div>

<div class="diag" id="diag">Waiting for frames...</div>

</div>

<div class="card">

<h2>Camera Rig & Detector Settings</h2>

<button id="b_cam" class="stop" onclick="toggleCam()">Stop Camera</button>

<h3>Camera Sensor</h3>

<div class="row"><label>AE Exposure Level (monitor fix)</label><input type="range" min="-2" max="2" value="-1" oninput="setVar('ae_level',this.value,'v_ae')"><span class="val" id="v_ae">-1</span></div>

<div class="row"><label>Brightness</label><input type="range" min="-2" max="2" value="0" oninput="setVar('brightness',this.value,'v_br')"><span class="val" id="v_br">0</span></div>

<div class="row"><label>Contrast</label><input type="range" min="-2" max="2" value="1" oninput="setVar('contrast',this.value,'v_co')"><span class="val" id="v_co">1</span></div>

<div class="row"><label>Saturation</label><input type="range" min="-2" max="2" value="1" oninput="setVar('saturation',this.value,'v_sa')"><span class="val" id="v_sa">1</span></div>

<div class="row">
<label for="qualityPreset">Preview Quality</label>
<select id="qualityPreset" onchange="if (this.value) applyPreviewQuality(Number(this.value))">
<option value="45">Low</option>
<option value="75" selected>Standard (Fast)</option>
<option value="90">High</option>
<option value="" disabled>Custom</option>
</select>
</div>
<div class="row">
<label for="qualitySlider">JPEG Quality</label>
<input id="qualitySlider" type="range" min="20" max="90" value="75"
       oninput="qualityInitialized=true; showPreviewQuality(Number(this.value))"
       onchange="applyPreviewQuality(Number(this.value))">
<output class="val" id="v_q" for="qualitySlider">75</output>
</div>
<span id="qualityError" role="status"></span>

<div class="row"><label>Manual Exposure (when AEC off)</label><input type="range" min="20" max="1200" step="20" value="300" oninput="setVar('aec_value',this.value,'v_ev')"><span class="val" id="v_ev">300</span></div>

<div class="btns">

<button id="b_vflip" class="on" onclick="tog('vflip',this)">V-Flip</button>

<button id="b_hmirror" class="on" onclick="tog('hmirror',this)">H-Mirror</button>

<button id="b_aec" class="on" onclick="tog('aec',this)">Auto Exposure: ON</button>

<button id="b_awb" class="on" onclick="tog('awb',this)">Auto WB: ON</button>

)rawliteral"
#if !PTL_TFT_ENABLED
R"rawliteral(
<button id="b_torch" class="alt" onclick="tog('torch',this)">Board LED (IO2)</button>
)rawliteral"
#endif
R"rawliteral(
</div>

<h3>PTL Detector Tuning</h3>

<div class="row"><label>Min Shape Match (IoU %)</label><input type="range" min="35" max="75" value="48" oninput="setVar('min_iou',this.value,'v_iou')"><span class="val" id="v_iou">48</span></div>

<div class="row"><label>Ink Sensitivity (Drop)</label><input type="range" min="16" max="60" value="26" oninput="setVar('ink_drop',this.value,'v_ink')"><span class="val" id="v_ink">26</span></div>

<div class="btns">

<button id="b_relax" class="alt" onclick="tog('relax_col',this)">Relaxed Color: OFF</button>

</div>

</div>

</div>

<script>

const letters=['A','B','C','D','E','F'];

const st={cam_run:1,vflip:1,hmirror:1,aec:1,awb:1,torch:0,relax_col:0};

function setVar(k,v,id){ document.getElementById(id).textContent=v; fetch(`/control?var=${k}&val=${v}`); }

let qualityInitialized = false;
let qualityRequests = Promise.resolve();
function showPreviewQuality(value) {
  document.getElementById('qualitySlider').value = value;
  document.getElementById('v_q').value = value;
  document.getElementById('qualityPreset').value = [45,75,90].includes(value) ? value : '';
}
function applyPreviewQuality(value) {
  qualityInitialized = true;
  showPreviewQuality(value);
  const error = document.getElementById('qualityError');
  qualityRequests = qualityRequests.then(async () => {
    try {
      const response = await fetch(`/control?var=quality&val=${value}`);
      if (!response.ok) throw new Error();
      error.textContent = '';
    } catch (err) {
      error.textContent = 'Preview quality could not be updated.';
    }
  });
}

function toggleCam(){

st.cam_run = st.cam_run ? 0 : 1;

const btn = document.getElementById('b_cam');

btn.className = st.cam_run ? 'stop' : 'start';

btn.textContent = st.cam_run ? 'Stop Camera' : 'Start Camera';

fetch(`/control?var=cam_run&val=${st.cam_run}`);

}

function tog(k,el){

st[k]=st[k]?0:1; el.className=st[k]?'on':'alt';

if(k==='aec') el.textContent='Auto Exposure: '+(st[k]?'ON':'OFF');

if(k==='awb') el.textContent='Auto WB: '+(st[k]?'ON':'OFF');

if(k==='relax_col') el.textContent='Relaxed Color: '+(st[k]?'ON':'OFF');

fetch(`/control?var=${k}&val=${st[k]}`);

}

function renderStatus(d, previewIntervalMs) {
  if (!qualityInitialized && Number.isInteger(d.quality)) {
    showPreviewQuality(d.quality);
    qualityInitialized = true;
  }

  const badge = document.getElementById('badge');
  const button = document.getElementById('b_cam');
  st.cam_run = d.running ? 1 : 0;
  button.className = d.running ? 'stop' : 'start';
  button.textContent = d.running ? 'Stop Camera' : 'Start Camera';

  if (!d.running) {
    badge.className = 'badge stopped';
    badge.textContent = 'CAMERA STOPPED — ALL LEDs OFF';
  } else if (d.ptl === 'NONE') {
    badge.className = 'badge';
    badge.textContent = 'NO PTL DETECTED — ALL LEDs OFF';
  } else {
    badge.className = 'badge active';
    badge.textContent = `PTL ${d.ptl} → LED ${d.led} (GPIO ${d.gpio}) ON [${d.iou}%]`;
  }

  document.getElementById('leds').innerHTML = letters.map((letter, i) =>
    `<div class="led ${d.running && d.led === i + 1 ? 'on' : ''}">LED ${i + 1}<br>${letter}</div>`
  ).join('');
  const previewTiming = previewIntervalMs === undefined ? '' : ` | preview ${previewIntervalMs} ms`;
  document.getElementById('diag').textContent = d.running
    ? `${d.diag} | white=${d.white} | frame ${d.ms} ms${previewTiming}`
    : 'Camera paused (Serial monitor paused)';
}

let previewUrl;
let previousPreviewMs;
let lastPreviewIntervalMs;
let lastPreviewId;
function placeMatch(id, [x, y, w, h]) {
  const box = document.getElementById(id);
  box.hidden = w <= 0 || h <= 0;
  if (box.hidden) return;
  const img = document.getElementById('cam');
  const frameWidth = Number(img.getAttribute('width'));
  const frameHeight = Number(img.getAttribute('height'));
  box.style.left = (100 * x / frameWidth) + '%';
  box.style.top = (100 * y / frameHeight) + '%';
  box.style.width = (100 * w / frameWidth) + '%';
  box.style.height = (100 * h / frameHeight) + '%';
}

async function refresh() {
  let delay = 100;
  const request = new AbortController();
  const timeout = setTimeout(() => request.abort(), 1500);
  try {
    const query = lastPreviewId === undefined ? '' : `&after=${lastPreviewId}`;
    const response = await fetch('/capture?live=1' + query, {cache: 'no-store', signal: request.signal});
    const status = response.headers.get('X-PTL-Status');
    if (!response.ok || !status) throw new Error('Missing camera status');
    const d = JSON.parse(status);
    if (!d.running) {
      previousPreviewMs = undefined;
      lastPreviewIntervalMs = undefined;
      lastPreviewId = undefined;
      delay = 350;
    } else if (response.status === 200) {
      const nextUrl = URL.createObjectURL(await response.blob());
      document.getElementById('cam').src = nextUrl;
      document.getElementById('overlays').hidden = d.native !== true;
      if (d.native === true) {
        placeMatch('labelBox', d.labelBox);
        placeMatch('letterBox', d.letterBox);
      }
      if (previewUrl) URL.revokeObjectURL(previewUrl);
      previewUrl = nextUrl;
      const now = performance.now();
      if (previousPreviewMs !== undefined) lastPreviewIntervalMs = Math.round(now - previousPreviewMs);
      previousPreviewMs = now;
      lastPreviewId = d.frameId;
      delay = 25;
    } else {
      delay = 50;
    }
    renderStatus(d, lastPreviewIntervalMs);
  } catch (err) {
    document.getElementById('diag').textContent = 'Waiting for the camera preview…';
  } finally {
    clearTimeout(timeout);
    setTimeout(refresh, delay);
  }
}

refresh();

</script></body></html>

)rawliteral";

  httpd_resp_set_type(req, "text/html");
  return httpd_resp_sendstr(req, HTML);
}

static const size_t STATUS_JSON_BYTES = 512;

static void formatStatusJson(char* json, size_t size, const PreviewStatus& status, bool nativePreview) {
  const bool running = status.running;
  const int active = running ? status.active : -1;
  const DetectResult& res = status.result;
  char ptl[] = "NONE";
  if (active >= 0) {
    ptl[0] = PTL_LETTERS[active];
    ptl[1] = '\0';
  }
  snprintf(json, size,
           "{\"running\":%s,\"ptl\":\"%s\",\"led\":%d,\"gpio\":%d,\"iou\":%d,"
           "\"white\":%d,\"ms\":%lu,\"diag\":\"%s\",\"quality\":%d,\"frameId\":%lu,"
           "\"native\":%s,\"labelBox\":[%d,%d,%d,%d],\"letterBox\":[%d,%d,%d,%d]}",
           running ? "true" : "false", ptl, active + 1,
           active >= 0 ? LED_PINS[active] : 0, active >= 0 ? res.iouPct : 0,
           running ? res.whiteCount : 0, running ? status.frameMs : 0,
           running ? res.diag : "Camera stopped", g_jpegQuality,
           static_cast<unsigned long>(status.frameId), nativePreview ? "true" : "false",
           res.px0, res.py0, res.px1 - res.px0, res.py1 - res.py0,
           res.bx, res.by, res.bw, res.bh);
}

static esp_err_t handleCapture(httpd_req_t* req) {
  char query[64]{};
  char value[12];
  httpd_req_get_url_query_str(req, query, sizeof(query));
  const bool live = httpd_query_key_value(query, "live", value, sizeof(value)) == ESP_OK;
  const bool hasPrevious = httpd_query_key_value(query, "after", value, sizeof(value)) == ESP_OK;
  const uint32_t previous = hasPrevious ? strtoul(value, nullptr, 10) : 0;

  // The HTTP task owns its copy while encoding or sending. The camera can publish a newer frame.
  xSemaphoreTake(g_previewMutex, portMAX_DELAY);
  const PreviewStatus status = g_preview;
  const bool newFrame = !live || (status.running && status.ready && (!hasPrevious || previous != status.frameId));
  const bool native = newFrame && live && g_jpegQuality == STANDARD_PREVIEW_QUALITY && status.jpegLen > 0;
  if (newFrame) {
    memcpy(g_httpFrame, native ? g_previewJpeg : g_previewBuf, native ? status.jpegLen : FRAME_BYTES);
  }
  xSemaphoreGive(g_previewMutex);

  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  char json[STATUS_JSON_BYTES];
  if (live) {
    formatStatusJson(json, sizeof(json), status, native);
    httpd_resp_set_hdr(req, "X-PTL-Status", json);
    if (!newFrame) {
      httpd_resp_set_status(req, "204 No Content");
      return httpd_resp_send(req, nullptr, 0);
    }
  }

  if (native) {
    httpd_resp_set_type(req, "image/jpeg");
    return httpd_resp_send(req, reinterpret_cast<const char*>(g_httpFrame), status.jpegLen);
  }

  uint8_t* jpg = nullptr;
  size_t length = 0;
  if (!fmt2jpg(g_httpFrame, FRAME_BYTES, IMG_W, IMG_H, PIXFORMAT_RGB565, g_jpegQuality, &jpg, &length) ||
      !jpg || !length) {
    free(jpg);
    return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JPEG encode failed");
  }
  httpd_resp_set_type(req, "image/jpeg");
  const esp_err_t sent = httpd_resp_send(req, reinterpret_cast<const char*>(jpg), length);
  free(jpg);
  return sent;
}

static esp_err_t handleStatus(httpd_req_t* req) {
  xSemaphoreTake(g_previewMutex, portMAX_DELAY);
  const PreviewStatus status = g_preview;
  xSemaphoreGive(g_previewMutex);
  char json[STATUS_JSON_BYTES];
  formatStatusJson(json, sizeof(json), status, false);
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_sendstr(req, json);
}

static esp_err_t handleControl(httpd_req_t* req) {
  char query[64];
  char value[16];
  CameraControl control{};
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
      httpd_query_key_value(query, "var", control.name, sizeof(control.name)) != ESP_OK ||
      httpd_query_key_value(query, "val", value, sizeof(value)) != ESP_OK) {
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing args");
  }
  control.value = atoi(value);
  if (strcmp(control.name, "quality") == 0) {
    g_jpegQuality = constrain(control.value, 20, 90);
  } else if (xQueueSend(g_cameraControls, &control, 0) != pdPASS) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    return httpd_resp_sendstr(req, "Camera controls busy");
  }
  return httpd_resp_sendstr(req, "OK");
}

static void applyCameraControl(const CameraControl& control) {
  const char* var = control.name;
  const int val = control.value;
  sensor_t* s = esp_camera_sensor_get();

  if (strcmp(var, "cam_run") == 0) setCameraRunning(val != 0);
  else if (strcmp(var, "ae_level") == 0 && s) s->set_ae_level(s, val);
  else if (strcmp(var, "brightness") == 0 && s) s->set_brightness(s, val);
  else if (strcmp(var, "contrast") == 0 && s) s->set_contrast(s, val);
  else if (strcmp(var, "saturation") == 0 && s) s->set_saturation(s, val);
  else if (strcmp(var, "vflip") == 0 && s) s->set_vflip(s, val);
  else if (strcmp(var, "hmirror") == 0 && s) s->set_hmirror(s, val);
  else if (strcmp(var, "aec") == 0 && s) s->set_exposure_ctrl(s, val);
  else if (strcmp(var, "aec_value") == 0 && s) s->set_aec_value(s, val);
  else if (strcmp(var, "awb") == 0 && s) { s->set_whitebal(s, val); s->set_awb_gain(s, val); }
  else if (strcmp(var, "min_iou") == 0) g_minIouPct = constrain(val, 30, 80);
  else if (strcmp(var, "ink_drop") == 0) g_inkMinDrop = constrain(val, 15, 70);
  else if (strcmp(var, "relax_col") == 0) g_relaxedColor = (val != 0);
#if !PTL_TFT_ENABLED
  else if (strcmp(var, "torch") == 0) {
    g_torchOn = (val != 0);
    digitalWrite(ONBOARD_LED_PIN, g_torchOn ? HIGH : LOW);
  }
#endif

  if (g_camRunning && strcmp(var, "cam_run") != 0) Serial.printf("[CTRL] %s = %d\n", var, val);
}

static bool startWebServer() {
  g_previewMutex = xSemaphoreCreateMutex();
  g_cameraControls = xQueueCreate(CAMERA_CONTROL_QUEUE_SIZE, sizeof(CameraControl));
  g_httpFrame = static_cast<uint8_t*>(ps_malloc(FRAME_BYTES));
  if (!g_previewMutex || !g_cameraControls || !g_httpFrame) return false;

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 8192;
#if !CONFIG_FREERTOS_UNICORE && (ARDUINO_RUNNING_CORE == 0 || ARDUINO_RUNNING_CORE == 1)
  config.core_id = 1 - ARDUINO_RUNNING_CORE;
#endif
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = 1;
  config.send_wait_timeout = 1;
  httpd_handle_t http = nullptr;
  if (httpd_start(&http, &config) != ESP_OK) return false;

  const httpd_uri_t routes[] = {
    {.uri = "/", .method = HTTP_GET, .handler = handleRoot},
    {.uri = "/capture", .method = HTTP_GET, .handler = handleCapture},
    {.uri = "/status", .method = HTTP_GET, .handler = handleStatus},
    {.uri = "/control", .method = HTTP_GET, .handler = handleControl},
  };
  for (const auto& route : routes) {
    if (httpd_register_uri_handler(http, &route) != ESP_OK) {
      httpd_stop(http);
      return false;
    }
  }
  return true;
}


// ============================================================================
