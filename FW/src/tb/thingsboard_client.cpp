#include "tb/thingsboard_client.h"

#include <esp_mac.h>
#include <esp_system.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace sm
{

namespace
{

constexpr size_t kRpcRequestPrefixLen = sizeof(app::kRpcRequestPrefix) - 1;

float round2(float value)
{
    return roundf(value * 100.0f) / 100.0f;
}

uint32_t extractUInt(JsonVariant value, const char* key1, const char* key2)
{
    if (value.is<JsonObject>())
    {
        JsonVariant first = value[key1];
        if (!first.isNull())
            return first.as<uint32_t>();

        JsonVariant second = value[key2];
        if (!second.isNull())
            return second.as<uint32_t>();

        JsonVariant inner = value["value"];
        if (!inner.isNull())
            return inner.as<uint32_t>();

        return 0;
    }

    if (value.is<const char*>())
        return static_cast<uint32_t>(
            strtoul(value.as<const char*>(), nullptr, 10));

    if (value.is<float>())
        return value.as<uint32_t>();

    return 0;
}

float extractFloat(JsonVariant value, const char* key1, const char* key2)
{
    if (value.is<JsonObject>())
    {
        JsonVariant first = value[key1];
        if (!first.isNull())
            return first.as<float>();

        JsonVariant second = value[key2];
        if (!second.isNull())
            return second.as<float>();

        JsonVariant inner = value["value"];
        if (!inner.isNull())
            return inner.as<float>();

        return 0.0f;
    }

    if (value.is<const char*>())
        return strtof(value.as<const char*>(), nullptr);

    if (value.is<float>())
        return value.as<float>();

    return 0.0f;
}

uint32_t extractAttributeUInt(JsonDocument& doc, const char* key)
{
    JsonVariant value = doc[key];
    if (value.isNull())
        return 0;

    if (value.is<JsonObject>())
    {
        JsonVariant inner = value["value"];
        if (!inner.isNull())
            return inner.as<uint32_t>();
    }

    return value.as<uint32_t>();
}

float extractAttributeFloat(JsonDocument& doc, const char* key)
{
    JsonVariant value = doc[key];
    if (value.isNull())
        return 0.0f;

    if (value.is<JsonObject>())
    {
        JsonVariant inner = value["value"];
        if (!inner.isNull())
            return inner.as<float>();
    }

    return value.as<float>();
}

const char* mqttStateName(int state)
{
    switch (state)
    {
        case -4: return "timeout";
        case -3: return "connection lost";
        case -2: return "connect failed";
        case -1: return "disconnected";
        case 0: return "connected";
        case 1: return "bad protocol";
        case 2: return "bad client id";
        case 3: return "unavailable";
        case 4: return "bad credentials";
        case 5: return "unauthorized";
        default: return "unknown";
    }
}

const char* resetReasonName(esp_reset_reason_t reason)
{
    switch (reason)
    {
        case ESP_RST_POWERON: return "poweron";
        case ESP_RST_EXT: return "external";
        case ESP_RST_SW: return "software";
        case ESP_RST_PANIC: return "panic";
        case ESP_RST_INT_WDT: return "int_wdt";
        case ESP_RST_TASK_WDT: return "task_wdt";
        case ESP_RST_WDT: return "wdt";
        case ESP_RST_DEEPSLEEP: return "deepsleep";
        case ESP_RST_BROWNOUT: return "brownout";
        default: return "unknown";
    }
}

}  // namespace

ThingsBoardClient* ThingsBoardClient::instance_ = nullptr;

ThingsBoardClient::ThingsBoardClient(DeviceSettings& settings,
                                     EnergyAccumulator& energy)
    : settings_(settings), energy_(energy), mqtt_(net_)
{
}

void ThingsBoardClient::begin(const Options& options)
{
    options_ = options;
    instance_ = this;

    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    snprintf(mac_, sizeof(mac_), "%02X:%02X:%02X:%02X:%02X:%02X",
             static_cast<unsigned>(mac[0]), static_cast<unsigned>(mac[1]),
             static_cast<unsigned>(mac[2]), static_cast<unsigned>(mac[3]),
             static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));

    snprintf(hostname_, sizeof(hostname_), "smart-meter-%02X%02X%02X",
             static_cast<unsigned>(mac[3]), static_cast<unsigned>(mac[4]),
             static_cast<unsigned>(mac[5]));

    snprintf(clientId_, sizeof(clientId_), "%s",
             options_.token != nullptr ? options_.token : "");
    snprintf(willTopic_, sizeof(willTopic_), "%s", app::kTelemetryTopic);

    Serial.printf("\r\n[TB] Firmware %s\r\n", options_.fwVersion);
    Serial.printf("[TB] Servidor %s:%u (TLS: %s)\r\n", options_.host,
                  static_cast<unsigned>(options_.port),
                  SM_TB_USE_TLS ? "sim" : "nao");

    if (options_.token == nullptr || strlen(options_.token) < 8 ||
        strstr(options_.token, "CHANGE") != nullptr ||
        strstr(options_.token, "COLE_") != nullptr)
    {
        Serial.println(
            "[TB] AVISO: access token nao configurado em include/secrets.h");
    }
    else
    {
        Serial.printf("[TB] Token %.4s... (%u caracteres)\r\n", options_.token,
                      static_cast<unsigned>(strlen(options_.token)));
    }

    mqtt_.setServer(options_.host, options_.port);
    mqtt_.setCallback(&ThingsBoardClient::callbackThunk);
    mqtt_.setKeepAlive(app::kMqttKeepAliveS);
    mqtt_.setSocketTimeout(app::kMqttSocketTimeoutS);

    if (!mqtt_.setBufferSize(app::kMqttBufferSize))
        Serial.println("[TB] AVISO: falha ao alocar o buffer MQTT");

#if SM_TB_USE_TLS
#ifdef SM_TB_CA_CERT
    net_.setCACert(SM_TB_CA_CERT);
    Serial.println("[TB] TLS com certificado CA configurado");
#else
    net_.setInsecure();
    Serial.println("[TB] AVISO: TLS sem validacao de certificado (setInsecure)");
#endif
#endif

    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);
    WiFi.setHostname(hostname_);

    Serial.printf("[WiFi] Conectando a \"%s\" (hostname %s)...\r\n",
                  options_.ssid, hostname_);
    WiFi.begin(options_.ssid, options_.password);

    lastWifiAttemptMs_ = millis();
    lastMqttAttemptMs_ = millis() - app::kMqttMinBackoffMs;
}

void ThingsBoardClient::update()
{
    const uint32_t now = millis();

    if (rebootRequested_ && static_cast<int32_t>(now - rebootAtMs_) >= 0)
    {
        Serial.println("[TB] Reiniciando por RPC...");
        energy_.flush();

        if (mqtt_.connected())
        {
            publishOnline(false);
            mqtt_.disconnect();
        }

        delay(100);
        ESP.restart();
        return;
    }

    if (WiFi.status() != WL_CONNECTED)
    {
        if (wifiWasConnected_)
        {
            wifiWasConnected_ = false;
            Serial.println("[WiFi] Desconectado");

            if (mqtt_.connected())
                mqtt_.disconnect();
            mqttWasConnected_ = false;
        }

        if (now - lastWifiAttemptMs_ >= app::kWifiRetryIntervalMs)
        {
            lastWifiAttemptMs_ = now;
            Serial.println("[WiFi] Reconectando...");
            WiFi.disconnect();
            WiFi.begin(options_.ssid, options_.password);
        }

        return;
    }

    if (!wifiWasConnected_)
    {
        wifiWasConnected_ = true;
        snprintf(ip_, sizeof(ip_), "%s", WiFi.localIP().toString().c_str());

        Serial.printf("[WiFi] Conectado: IP %s | RSSI %d dBm\r\n", ip_,
                      static_cast<int>(WiFi.RSSI()));

        mqttBackoffMs_ = app::kMqttMinBackoffMs;
        lastMqttAttemptMs_ = now - mqttBackoffMs_;
    }

    if (!mqtt_.connected())
    {
        if (mqttWasConnected_)
        {
            mqttWasConnected_ = false;
            Serial.println("[TB] Conexao MQTT perdida");
        }

        if (now - lastMqttAttemptMs_ >= mqttBackoffMs_)
        {
            lastMqttAttemptMs_ = now;
            connectMqtt();
        }

        return;
    }

    mqtt_.loop();

    if (!mqtt_.connected() && mqttWasConnected_)
    {
        mqttWasConnected_ = false;
        Serial.println("[TB] Conexao MQTT encerrada");
    }
}

void ThingsBoardClient::connectMqtt()
{
    Serial.printf("[TB] Conectando MQTT em %s:%u...\r\n", options_.host,
                  static_cast<unsigned>(options_.port));

    const bool ok =
        mqtt_.connect(clientId_, options_.token, "", willTopic_, 0, false,
                      app::kWillPayload);

    if (!ok)
    {
        const int state = mqtt_.state();
        Serial.printf("[TB] Falha MQTT: state=%d (%s). Nova tentativa em %lu ms\r\n",
                      state, mqttStateName(state),
                      static_cast<unsigned long>(mqttBackoffMs_));

        mqttBackoffMs_ *= 2;
        if (mqttBackoffMs_ > app::kMqttMaxBackoffMs)
            mqttBackoffMs_ = app::kMqttMaxBackoffMs;

        return;
    }

    Serial.printf("[TB] MQTT conectado (IP %s, RSSI %d dBm)\r\n", ip_,
                  static_cast<int>(WiFi.RSSI()));

    mqttWasConnected_ = true;
    mqttBackoffMs_ = app::kMqttMinBackoffMs;

    publishAttributes();

    if (!mqtt_.subscribe(app::kRpcRequestTopic))
        Serial.println("[TB] AVISO: falha ao assinar o topico de RPC");

    if (!mqtt_.subscribe(app::kAttributesTopic))
        Serial.println("[TB] AVISO: falha ao assinar shared attributes");

    publishOnline(true);
}

void ThingsBoardClient::callbackThunk(char* topic, uint8_t* payload,
                                      unsigned int length)
{
    if (instance_ != nullptr)
        instance_->handleMessage(topic, payload, length);
}

void ThingsBoardClient::handleMessage(char* topic, uint8_t* payload,
                                      unsigned int length)
{
    if (strncmp(topic, app::kRpcRequestPrefix, kRpcRequestPrefixLen) == 0)
    {
        handleRpc(topic + kRpcRequestPrefixLen, payload, length);
        return;
    }

    if (strcmp(topic, app::kAttributesTopic) == 0)
        handleSharedAttributes(payload, length);
}

void ThingsBoardClient::handleRpc(const char* requestId,
                                  const uint8_t* payload, unsigned int length)
{
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, payload, length);

    if (error)
    {
        Serial.printf("[TB] RPC %s: JSON invalido (%s)\r\n", requestId,
                      error.c_str());
        sendRpcError(requestId, "invalid json");
        return;
    }

    const char* method = doc["method"] | "";
    JsonVariant params = doc["params"];

    Serial.printf("[TB] RPC %s: %s\r\n", requestId, method);

    if (strcmp(method, "setTelemetryInterval") == 0 ||
        strcmp(method, "setTelemetryIntervalS") == 0 ||
        strcmp(method, "setInterval") == 0)
    {
        const uint32_t seconds = extractUInt(params, "interval_s", "interval");
        if (seconds == 0)
        {
            sendRpcError(requestId, "invalid interval");
            return;
        }

        settings_.setTelemetryIntervalS(seconds);
        publishAttributes();

        JsonDocument response;
        response["ok"] = true;
        response["telemetry_interval_s"] = settings_.telemetryIntervalS();
        sendRpcResponse(requestId, response);
        return;
    }

    if (strcmp(method, "setPhaseThreshold") == 0 ||
        strcmp(method, "setPhaseThresholdV") == 0)
    {
        const float volts = extractFloat(params, "threshold_v", "threshold");
        if (volts <= 0.0f)
        {
            sendRpcError(requestId, "invalid threshold");
            return;
        }

        settings_.setPhaseThresholdV(volts);
        publishAttributes();

        JsonDocument response;
        response["ok"] = true;
        response["phase_threshold_v"] = round2(settings_.phaseThresholdV());
        sendRpcResponse(requestId, response);
        return;
    }

    if (strcmp(method, "getStatus") == 0)
    {
        JsonDocument response;
        response["ok"] = true;
        response["fw_version"] = options_.fwVersion;
        response["ip"] = ip_;
        response["mac"] = mac_;
        response["wifi_connected"] = wifiConnected();
        response["mqtt_connected"] = mqttConnected();
        response["wifi_rssi"] = rssi();
        response["uptime_s"] = millis() / 1000;
        response["free_heap"] = ESP.getFreeHeap();
        response["telemetry_interval_s"] = settings_.telemetryIntervalS();
        response["phase_threshold_v"] = round2(settings_.phaseThresholdV());
        response["energy_import_kwh"] = energy_.importKwh();
        response["energy_export_kwh"] = energy_.exportKwh();
        response["energy_reactive_import_kvarh"] =
            energy_.reactiveImportKvarh();
        response["energy_reactive_export_kvarh"] =
            energy_.reactiveExportKvarh();
        response["meter_ok"] = hasTelemetry_ ? lastTelemetry_.meterOk : false;

        if (hasTelemetry_)
        {
            response["sample"] = lastTelemetry_.sample;
            response["active_power_total"] = lastTelemetry_.activePowerTotal;
            response["reactive_power_total"] =
                lastTelemetry_.reactivePowerTotal;
            response["voltage_a"] = round2(lastTelemetry_.voltage[0]);
            response["voltage_b"] = round2(lastTelemetry_.voltage[1]);
            response["voltage_c"] = round2(lastTelemetry_.voltage[2]);
        }

        sendRpcResponse(requestId, response);
        return;
    }

    if (strcmp(method, "resetEnergy") == 0)
    {
        energy_.reset();

        JsonDocument response;
        response["ok"] = true;
        response["energy_import_kwh"] = 0.0;
        response["energy_export_kwh"] = 0.0;
        response["energy_reactive_import_kvarh"] = 0.0;
        response["energy_reactive_export_kvarh"] = 0.0;
        sendRpcResponse(requestId, response);
        return;
    }

    if (strcmp(method, "reboot") == 0)
    {
        JsonDocument response;
        response["ok"] = true;
        response["reboot_in_ms"] = 1000;
        sendRpcResponse(requestId, response);

        rebootRequested_ = true;
        rebootAtMs_ = millis() + 1000;
        Serial.println("[TB] Reboot agendado (RPC)");
        return;
    }

    sendRpcError(requestId, "unknown method");
}

void ThingsBoardClient::handleSharedAttributes(const uint8_t* payload,
                                               unsigned int length)
{
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, payload, length);

    if (error)
    {
        Serial.printf("[TB] Shared attributes: JSON invalido (%s)\r\n",
                      error.c_str());
        return;
    }

    bool changed = false;

    const uint32_t seconds = extractAttributeUInt(doc, "telemetry_interval_s");
    if (seconds > 0 && settings_.setTelemetryIntervalS(seconds))
        changed = true;

    const float volts = extractAttributeFloat(doc, "phase_threshold_v");
    if (volts > 0.0f && settings_.setPhaseThresholdV(volts))
        changed = true;

    if (changed)
    {
        Serial.println("[TB] Shared attributes aplicados");
        publishAttributes();
    }
}

void ThingsBoardClient::publishAttributes()
{
    if (!mqtt_.connected())
        return;

    JsonDocument doc;
    doc["fw_version"] = options_.fwVersion;
    doc["device_name"] = options_.deviceName;
    doc["ip"] = ip_;
    doc["mac"] = mac_;
    doc["hostname"] = hostname_;
    doc["telemetry_interval_s"] = settings_.telemetryIntervalS();
    doc["phase_threshold_v"] = round2(settings_.phaseThresholdV());
    doc["reset_reason"] = resetReasonName(esp_reset_reason());
    doc["chip"] = ESP.getChipModel();
    doc["flash_mb"] =
        static_cast<uint32_t>(ESP.getFlashChipSize() / (1024UL * 1024UL));

    const size_t needed = measureJson(doc);
    if (needed + 1 > sizeof(payload_))
    {
        Serial.println("[TB] ERRO: atributos maiores que o buffer");
        return;
    }

    const size_t length = serializeJson(doc, payload_, sizeof(payload_));
    if (!mqtt_.publish(app::kAttributesTopic,
                       reinterpret_cast<const uint8_t*>(payload_), length))
    {
        Serial.println("[TB] AVISO: falha ao publicar atributos");
    }
}

void ThingsBoardClient::publishOnline(bool online)
{
    if (!mqtt_.connected())
        return;

    const char* message = online ? "{\"online\":true}" : "{\"online\":false}";
    mqtt_.publish(app::kTelemetryTopic,
                  reinterpret_cast<const uint8_t*>(message), strlen(message));
}

bool ThingsBoardClient::publishTelemetry(const Telemetry& telemetry)
{
    if (!mqtt_.connected())
        return false;

    const size_t length =
        buildTelemetryJson(telemetry, payload_, sizeof(payload_));

    if (length == 0)
    {
        Serial.println("[TB] ERRO: telemetria maior que o buffer");
        return false;
    }

#if SM_DEBUG_TELEMETRY
    Serial.printf("[TB] TX %s\r\n", payload_);
#endif

    if (!mqtt_.publish(app::kTelemetryTopic,
                       reinterpret_cast<const uint8_t*>(payload_), length))
    {
        const uint32_t now = millis();
        if (now - lastPublishFailLogMs_ >= 5000)
        {
            lastPublishFailLogMs_ = now;
            Serial.printf("[TB] AVISO: falha ao publicar telemetria (state=%d)\r\n",
                          mqtt_.state());
        }
        return false;
    }

    lastTelemetry_ = telemetry;
    hasTelemetry_ = true;
    ++publishCount_;
    return true;
}

bool ThingsBoardClient::publishHeartbeat(bool meterOk, uint32_t uptimeS,
                                         int rssiValue, uint32_t freeHeap)
{
    if (!mqtt_.connected())
        return false;

    const size_t length = buildHeartbeatJson(meterOk, uptimeS, rssiValue,
                                             freeHeap, payload_,
                                             sizeof(payload_));

    if (length == 0)
        return false;

    if (!mqtt_.publish(app::kTelemetryTopic,
                       reinterpret_cast<const uint8_t*>(payload_), length))
        return false;

    lastTelemetry_.meterOk = meterOk;
    lastTelemetry_.uptimeS = uptimeS;
    lastTelemetry_.rssi = rssiValue;
    lastTelemetry_.freeHeap = freeHeap;
    ++publishCount_;
    return true;
}

void ThingsBoardClient::sendRpcResponse(const char* requestId,
                                        JsonDocument& doc)
{
    if (!mqtt_.connected())
        return;

    const size_t needed = measureJson(doc);
    if (needed + 1 > sizeof(payload_))
    {
        Serial.println("[TB] ERRO: resposta RPC maior que o buffer");
        return;
    }

    const size_t length = serializeJson(doc, payload_, sizeof(payload_));

    const int written =
        snprintf(topic_, sizeof(topic_), "%s%s", app::kRpcResponsePrefix,
                 requestId);
    if (written < 0 || static_cast<size_t>(written) >= sizeof(topic_))
    {
        Serial.println("[TB] ERRO: topico de resposta RPC muito longo");
        return;
    }

    if (!mqtt_.publish(topic_, reinterpret_cast<const uint8_t*>(payload_),
                       length))
        Serial.println("[TB] AVISO: falha ao publicar resposta RPC");
}

void ThingsBoardClient::sendRpcError(const char* requestId,
                                     const char* error)
{
    JsonDocument doc;
    doc["ok"] = false;
    doc["error"] = error;
    sendRpcResponse(requestId, doc);
}

void ThingsBoardClient::requestReconnect()
{
    Serial.println("[TB] Reconexao solicitada");

    if (mqtt_.connected())
    {
        publishOnline(false);
        mqtt_.disconnect();
    }

    mqttWasConnected_ = false;
    mqttBackoffMs_ = app::kMqttMinBackoffMs;
    lastMqttAttemptMs_ = millis() - mqttBackoffMs_;

    WiFi.disconnect();
    wifiWasConnected_ = false;
    lastWifiAttemptMs_ = millis() - app::kWifiRetryIntervalMs;
}

bool ThingsBoardClient::wifiConnected() const
{
    return WiFi.status() == WL_CONNECTED;
}

bool ThingsBoardClient::mqttConnected()
{
    return mqtt_.connected();
}

int ThingsBoardClient::rssi() const
{
    return WiFi.status() == WL_CONNECTED ? static_cast<int>(WiFi.RSSI()) : 0;
}

}  // namespace sm
