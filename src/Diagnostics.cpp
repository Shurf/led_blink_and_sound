#include "Diagnostics.h"
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "esp_system.h"

// Persisted across reboots in NVS namespace "diag".
static Preferences prefs;
static WebServer   server(80);

static uint32_t bootCount     = 0;                 // total boots seen
static esp_reset_reason_t thisReason;              // why the PREVIOUS boot ended
static esp_reset_reason_t prevReason;              // reason stored one boot earlier
static uint32_t prevAliveSec  = 0;                 // how long last session ran
static uint32_t maxAliveSec   = 0;                 // longest session ever
static uint32_t minFreeHeap   = 0xFFFFFFFF;        // low-water heap this session

static unsigned long lastHeartbeatMs = 0;
static const uint32_t HEARTBEAT_INTERVAL_MS = 300000UL; // 5 min (keeps flash wear low)

static const char* reasonStr(esp_reset_reason_t r)
{
  switch (r) {
    case ESP_RST_POWERON:   return "POWERON (normal power-up)";
    case ESP_RST_EXT:       return "EXT (external reset)";
    case ESP_RST_SW:        return "SW (software restart)";
    case ESP_RST_PANIC:     return "PANIC (code crash)";
    case ESP_RST_INT_WDT:   return "INT_WDT (interrupt watchdog)";
    case ESP_RST_TASK_WDT:  return "TASK_WDT (task watchdog / hang)";
    case ESP_RST_WDT:       return "WDT (other watchdog)";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT:  return "BROWNOUT (power sag)";
    case ESP_RST_SDIO:      return "SDIO";
    default:                return "UNKNOWN";
  }
}

static void handleStatus()
{
  uint32_t upSec = millis() / 1000;
  String html;
  html.reserve(900);
  html  = F("<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'>");
  html += F("<style>body{font-family:system-ui;margin:24px;max-width:520px}"
            "h1{font-size:1.2rem}table{border-collapse:collapse;width:100%}"
            "td{padding:6px 8px;border-bottom:1px solid #ccc}td:first-child{color:#666}"
            "code{background:#eee;padding:1px 5px;border-radius:4px}</style>");
  html += F("<h1>Lightning controller &middot; status</h1><table>");
  html += "<tr><td>Boot count</td><td><b>" + String(bootCount) + "</b></td></tr>";
  html += "<tr><td>Last reset reason</td><td><code>" + String(reasonStr(thisReason)) + "</code></td></tr>";
  html += "<tr><td>Prior reset reason</td><td><code>" + String(reasonStr(prevReason)) + "</code></td></tr>";
  html += "<tr><td>Last session ran</td><td>" + String(prevAliveSec) + " s (" + String(prevAliveSec / 60) + " min)</td></tr>";
  html += "<tr><td>Longest session</td><td>" + String(maxAliveSec) + " s (" + String(maxAliveSec / 60) + " min)</td></tr>";
  html += "<tr><td>Uptime now</td><td>" + String(upSec) + " s (" + String(upSec / 60) + " min)</td></tr>";
  html += "<tr><td>Free heap</td><td>" + String(ESP.getFreeHeap()) + " B</td></tr>";
  html += "<tr><td>Min free heap</td><td>" + String(minFreeHeap) + " B</td></tr>";
  html += "<tr><td>WiFi RSSI</td><td>" + String(WiFi.RSSI()) + " dBm</td></tr>";
  html += "<tr><td>IP</td><td>" + WiFi.localIP().toString() + "</td></tr>";
  html += F("</table><p style='color:#888;font-size:.85rem'>Heartbeat persists every 5 min; "
            "\"last session ran\" is accurate to ~5 min.</p>");
  server.send(200, "text/html", html);
}

void diagBegin()
{
  thisReason = esp_reset_reason();

  prefs.begin("diag", false);
  bootCount    = prefs.getUInt("boots", 0) + 1;
  prevReason   = (esp_reset_reason_t)prefs.getUChar("rr", (uint8_t)ESP_RST_UNKNOWN);
  prevAliveSec = prefs.getUInt("alive", 0);
  maxAliveSec  = prefs.getUInt("maxalive", 0);

  prefs.putUInt("boots", bootCount);
  prefs.putUChar("rr", (uint8_t)thisReason);
  prefs.putUInt("alive", 0);            // reset the heartbeat for this new session

  Serial.printf("[diag] boot #%u, last reset: %s, prev session ~%us\n",
                bootCount, reasonStr(thisReason), prevAliveSec);

  server.on("/", handleStatus);
  server.on("/status", handleStatus);
  server.begin();
}

void diagHandle()
{
  server.handleClient();

  uint32_t h = ESP.getFreeHeap();
  if (h < minFreeHeap) minFreeHeap = h;

  unsigned long now = millis();
  if (now - lastHeartbeatMs >= HEARTBEAT_INTERVAL_MS) {
    lastHeartbeatMs = now;
    uint32_t aliveSec = now / 1000;
    prefs.putUInt("alive", aliveSec);   // "we got at least this far" survives a crash
    if (aliveSec > maxAliveSec) {
      maxAliveSec = aliveSec;
      prefs.putUInt("maxalive", maxAliveSec);
    }
  }
}
