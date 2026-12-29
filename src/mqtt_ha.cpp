#include "mqtt_ha.h"
#include "ch2o_sensor.h"
#include "power_monitor.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <Preferences.h>

static WiFiClient s_wifiClient;
static PubSubClient s_mqtt(s_wifiClient);
static Preferences s_prefs;

static String s_host;
static uint16_t s_port = 1883;
static String s_user;
static String s_pass;
static String s_devId;
static String s_stateTopic;
static String s_availTopic;
static unsigned long s_lastPubMs = 0;
static unsigned long s_lastRetryMs = 0;

static void publishDiscoveryEntity(const char* objId, const char* name, const char* unit,
                                   const char* devClass, const char* icon, const char* valTpl) {
  char topic[96];
  snprintf(topic, sizeof(topic), "homeassistant/sensor/%s/%s/config", s_devId.c_str(), objId);

  char devClassPart[48] = "";
  if (devClass && devClass[0] != '\0') {
    snprintf(devClassPart, sizeof(devClassPart), "\"dev_cla\":\"%s\",", devClass);
  }
  char iconPart[48] = "";
  if (icon && icon[0] != '\0') {
    snprintf(iconPart, sizeof(iconPart), "\"ic\":\"%s\",", icon);
  }

  char payload[460];
  snprintf(payload, sizeof(payload),
           "{\"name\":\"%s\",\"uniq_id\":\"%s_%s\",\"stat_t\":\"%s\",\"avty_t\":\"%s\","
           "\"unit_of_meas\":\"%s\",%s%s\"stat_cla\":\"measurement\",\"val_tpl\":\"%s\","
           "\"dev\":{\"ids\":[\"%s\"],\"name\":\"CH2O Monitor\",\"mdl\":\"GB01-CH2O\",\"mf\":\"DIY\"}}",
           name, s_devId.c_str(), objId, s_stateTopic.c_str(), s_availTopic.c_str(),
           unit, devClassPart, iconPart, valTpl, s_devId.c_str());

  s_mqtt.publish(topic, payload, true);
}

static void publishAllDiscovery() {
  publishDiscoveryEntity("ch2o_mgm3", "CH2O", "mg/m\xc2\xb3", nullptr, "mdi:molecule", "{{ value_json.mgm3 }}");
  publishDiscoveryEntity("ch2o_ppb", "CH2O PPB", "ppb", nullptr, "mdi:molecule", "{{ value_json.ppb }}");
  publishDiscoveryEntity("bat_pct", "Battery", "%", "battery", nullptr, "{{ value_json.bat_pct }}");
  publishDiscoveryEntity("bat_v", "Battery Voltage", "V", "voltage", nullptr, "{{ value_json.bat_v }}");
}

void mqttInit() {
  uint32_t chip = (uint32_t)(ESP.getEfuseMac() & 0xFFFFFF);
  char idBuf[24];
  snprintf(idBuf, sizeof(idBuf), "ch2o_%06x", chip);
  s_devId = idBuf;
  s_stateTopic = "ch2o_monitor/" + s_devId + "/state";
  s_availTopic = "ch2o_monitor/" + s_devId + "/status";

  s_prefs.begin("mqtt", true);
  s_host = s_prefs.getString("host", "");
  s_port = s_prefs.getUShort("port", 1883);
  s_user = s_prefs.getString("user", "");
  s_pass = s_prefs.getString("pass", "");
  s_prefs.end();

  s_mqtt.setBufferSize(512);
  if (!s_host.isEmpty()) {
    s_mqtt.setServer(s_host.c_str(), s_port);
  }
}

void mqttSaveConfig(const String& host, uint16_t port, const String& user, const String& pass) {
  s_host = host;
  s_host.trim();
  s_port = (port > 0) ? port : 1883;
  s_user = user;
  s_user.trim();
  s_pass = pass;

  s_prefs.begin("mqtt", false);
  s_prefs.putString("host", s_host);
  s_prefs.putUShort("port", s_port);
  s_prefs.putString("user", s_user);
  s_prefs.putString("pass", s_pass);
  s_prefs.end();

  if (s_mqtt.connected()) {
    s_mqtt.disconnect();
  }
  if (!s_host.isEmpty()) {
    s_mqtt.setServer(s_host.c_str(), s_port);
  }
  s_lastRetryMs = 0;
  s_lastPubMs = 0;
}

String mqttGetHost() { return s_host; }
uint16_t mqttGetPort() { return s_port; }
String mqttGetUser() { return s_user; }
bool mqttIsConnected() { return s_mqtt.connected(); }

void mqttLoop() {
  if (WiFi.status() != WL_CONNECTED || s_host.isEmpty()) {
    if (s_mqtt.connected()) s_mqtt.disconnect();
    return;
  }

  unsigned long now = millis();
  if (!s_mqtt.connected()) {
    if (s_lastRetryMs != 0 && (now - s_lastRetryMs < 10000)) {
      return;
    }
    s_lastRetryMs = now;
    bool ok = s_user.isEmpty()
                  ? s_mqtt.connect(s_devId.c_str(), s_availTopic.c_str(), 0, true, "offline")
                  : s_mqtt.connect(s_devId.c_str(), s_user.c_str(), s_pass.c_str(),
                                   s_availTopic.c_str(), 0, true, "offline");
    if (!ok) {
      Serial.printf("[MQTT] Connect failed, rc=%d\n", s_mqtt.state());
      return;
    }
    Serial.println("[MQTT] Connected to Home Assistant broker");
    s_mqtt.publish(s_availTopic.c_str(), "online", true);
    publishAllDiscovery();
    s_lastPubMs = 0;
  }

  s_mqtt.loop();

  if (ch2oIsOnline() && (s_lastPubMs == 0 || (now - s_lastPubMs >= 5000))) {
    s_lastPubMs = now;
    float batV = powerReadBatVoltage();
    char json[128];
    snprintf(json, sizeof(json), "{\"mgm3\":%.3f,\"ppb\":%u,\"bat_pct\":%d,\"bat_v\":%.2f}",
             ch2oGetMgM3(), ch2oGetPpb(), powerCalcBatPercent(batV), batV);
    s_mqtt.publish(s_stateTopic.c_str(), json);
  }
}
