#include "web_server.h"
#include "config.h"
#include "ch2o_sensor.h"
#include "power_monitor.h"
#include "mqtt_ha.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <time.h>

static WebServer server(80);
static Preferences prefs;
static bool s_apClosed = false;
static unsigned long s_wifiLostMs = 0;

static void handleRoot() {
  float mgm3 = ch2oGetMgM3();
  uint16_t ppb = ch2oGetPpb();
  float batV = powerReadBatVoltage();
  int batPct = powerCalcBatPercent(batV);
  bool usbIn = powerIsUsbConnected();
  bool online = ch2oIsOnline();

  String status = !online ? "Offline" : (mgm3 > CH2O_HIGH_MGM3 ? "HIGH (!)" : (mgm3 > CH2O_WARN_MGM3 ? "Warning" : "Normal"));
  String color = !online ? "#94a3b8" : (mgm3 > CH2O_HIGH_MGM3 ? "#ef4444" : (mgm3 > CH2O_WARN_MGM3 ? "#f59e0b" : "#22c55e"));

  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<meta http-equiv='refresh' content='2'>"
                "<title>CH2O Monitor</title>"
                "<style>body{font-family:system-ui;background:#0f172a;color:#f8fafc;text-align:center;padding:24px;margin:0}"
                ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:360px;margin:auto;box-shadow:0 8px 24px rgba(0,0,0,.3)}"
                ".val{font-size:48px;font-weight:700;margin:12px 0;color:" + color + "}"
                ".sub{color:#94a3b8;font-size:14px;margin:6px 0}"
                "a{color:#38bdf8;font-size:13px;margin:0 10px;text-decoration:none}</style></head><body>"
                "<div class='card'><h2>CH2O Monitor V2.1</h2>"
                "<div class='val'>" + String(mgm3, 3) + "</div>"
                "<div class='sub'>mg/m&sup3; &bull; " + String(ppb) + " ppb</div>"
                "<div class='sub'>Status: <b style='color:" + color + "'>" + status + "</b></div><hr style='border-color:#334155;margin:16px 0'>"
                "<div class='sub'>Power: " + String(usbIn ? "USB 5V" : "Battery") + " &bull; " + String(batV, 2) + "V (" + String(batPct) + "%)</div>"
                "<div style='margin-top:14px'><a href='/wifi'>Wi-Fi 配网</a><a href='/mqtt'>HA / MQTT</a><a href='/update'>OTA 升级</a></div>"
                "</div></body></html>";
  server.send(200, "text/html", html);
}

static void handleWifiPage() {
  int n = WiFi.scanNetworks();
  String opts = "";
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    opts += "<option value='" + s + "'>" + s + " (" + String(WiFi.RSSI(i)) + "dBm)</option>";
  }
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>Wi-Fi 配网</title>"
                "<style>body{font-family:system-ui;background:#0f172a;color:#f8fafc;text-align:center;padding:24px}"
                ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:360px;margin:auto}"
                "select,input{width:100%;padding:10px;margin:8px 0;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#f8fafc;box-sizing:border-box}"
                "button{width:100%;padding:10px;margin-top:12px;border-radius:8px;border:0;background:#38bdf8;color:#0f172a;font-weight:700}</style></head><body>"
                "<div class='card'><h3>选择 Wi-Fi (仅支持 2.4G)</h3>"
                "<form method='POST' action='/wifi'>"
                "<select name='ssid'>" + opts + "</select>"
                "<input type='password' name='pass' placeholder='输入 Wi-Fi 密码'>"
                "<button type='submit'>保存并连接</button>"
                "</form></div></body></html>";
  server.send(200, "text/html", html);
}

static void handleWifiSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  server.send(200, "text/html", "<html><meta charset='utf-8'><body style='background:#0f172a;color:#f8fafc;text-align:center;padding:40px'><h3>已保存，正在重启连接 " + ssid + "...</h3></body></html>");
  delay(800);
  ESP.restart();
}

static void handleUpdatePage() {
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>OTA Update</title>"
                "<style>body{font-family:system-ui;background:#0f172a;color:#f8fafc;text-align:center;padding:24px}"
                ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:360px;margin:auto}</style></head><body>"
                "<div class='card'><h3>无线 OTA 固件升级</h3>"
                "<form method='POST' action='/update' enctype='multipart/form-data'>"
                "<input type='file' name='update' accept='.bin' required style='margin:16px 0;color:#cbd5e1'><br>"
                "<button type='submit' style='padding:10px 24px;border-radius:8px;border:0;background:#38bdf8;color:#0f172a;font-weight:700'>上传并升级</button>"
                "</form><p style='font-size:12px;color:#94a3b8;margin-top:16px'>选择 .pio/build/esp32-c3-supermini/firmware.bin</p>"
                "</div></body></html>";
  server.send(200, "text/html", html);
}

static void handleUpdatePost() {
  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", Update.hasError() ? "OTA Failed!" : "OTA Success! Rebooting...");
  delay(300);
  ESP.restart();
}

static void handleUpdateUpload() {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    Update.write(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    Update.end(true);
  }
}

static void handleMqttPage() {
  String host = mqttGetHost();
  uint16_t port = mqttGetPort();
  String user = mqttGetUser();
  String st = host.isEmpty() ? "未配置" : (mqttIsConnected() ? "已连接" : "未连接");
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>HA / MQTT 配置</title>"
                "<style>body{font-family:system-ui;background:#0f172a;color:#f8fafc;text-align:center;padding:24px}"
                ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:360px;margin:auto}"
                "input{width:100%;padding:10px;margin:8px 0;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#f8fafc;box-sizing:border-box}"
                "button{width:100%;padding:10px;margin-top:12px;border-radius:8px;border:0;background:#38bdf8;color:#0f172a;font-weight:700}</style></head><body>"
                "<div class='card'><h3>Home Assistant (MQTT)</h3>"
                "<div style='font-size:13px;color:#94a3b8;margin-bottom:10px'>当前状态: " + st + "</div>"
                "<form method='POST' action='/mqtt'>"
                "<input name='host' placeholder='MQTT 服务器 IP (如 192.168.1.10)' value='" + host + "'>"
                "<input name='port' type='number' placeholder='端口 (默认 1883)' value='" + String(port) + "'>"
                "<input name='user' placeholder='用户名 (可选)' value='" + user + "'>"
                "<input name='pass' type='password' placeholder='密码 (留空则不修改或无密码)'>"
                "<button type='submit'>保存并连接</button></form>"
                "<p style='font-size:12px;color:#94a3b8;margin-top:12px'>连接后将自动在 Home Assistant 中发现 CH2O Monitor 设备</p>"
                "<div style='margin-top:14px'><a href='/' style='color:#38bdf8;font-size:13px;text-decoration:none'>返回首页</a></div>"
                "</div></body></html>";
  server.send(200, "text/html", html);
}

static void handleMqttSave() {
  uint16_t port = (uint16_t)server.arg("port").toInt();
  mqttSaveConfig(server.arg("host"), port, server.arg("user"), server.arg("pass"));
  server.sendHeader("Location", "/mqtt");
  server.send(302, "text/plain", "");
}

void webInit() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);

  prefs.begin("wifi", true);
  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  prefs.end();

  if (ssid.length() > 0) {
    WiFi.begin(ssid.c_str(), pass.c_str());
  } else if (strlen(STA_SSID) > 0 && strcmp(STA_SSID, "你的WiFi名称") != 0) {
    WiFi.begin(STA_SSID, STA_PASS);
  }

  server.on("/", handleRoot);
  server.on("/wifi", HTTP_GET, handleWifiPage);
  server.on("/wifi", HTTP_POST, handleWifiSave);
  server.on("/mqtt", HTTP_GET, handleMqttPage);
  server.on("/mqtt", HTTP_POST, handleMqttSave);
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdatePost, handleUpdateUpload);
  server.begin();
}

void webLoop() {
  wl_status_t st = WiFi.status();
  if (st == WL_CONNECTED) {
    s_wifiLostMs = 0;
    if (!s_apClosed) {
      s_apClosed = true;
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
      Serial.printf("[WiFi] Connected! IP: %s (AP closed)\n", WiFi.localIP().toString().c_str());
    }
  } else if (s_apClosed) {
    if (s_wifiLostMs == 0) {
      s_wifiLostMs = millis();
    } else if (millis() - s_wifiLostMs >= 30000) {
      s_apClosed = false;
      s_wifiLostMs = 0;
      WiFi.mode(WIFI_AP_STA);
      WiFi.softAP(AP_SSID, AP_PASS);
      Serial.println("[WiFi] Connection lost, AP reopened");
    }
  }
  server.handleClient();
}

void webResetWiFi() {
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
  delay(200);
  ESP.restart();
}
