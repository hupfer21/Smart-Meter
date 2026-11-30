#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include "app_config.h"
#include "tb/device_settings.h"
#include "tb/energy_accumulator.h"
#include "tb/telemetry.h"

#if SM_TB_USE_TLS
#include <WiFiClientSecure.h>
#endif

namespace sm
{

/**
 * Cliente Wi-Fi + MQTT do ThingsBoard.
 *
 * Responsabilidades:
 *  - manter a conexao Wi-Fi com reconexao automatica e backoff;
 *  - conectar no ThingsBoard usando o access token do dispositivo;
 *  - publicar telemetria, atributos e heartbeat;
 *  - receber RPCs (setTelemetryInterval, setPhaseThreshold, getStatus,
 *    resetEnergy, reboot) e shared attributes.
 *
 * O loop principal continua amostrando o ATM90E36 mesmo sem rede; a
 * publicacao e apenas pulada enquanto o MQTT estiver desconectado.
 */
class ThingsBoardClient
{
public:
    struct Options
    {
        const char* ssid = "";
        const char* password = "";
        const char* host = "";
        uint16_t port = 1883;
        const char* token = "";
        const char* fwVersion = "";
        const char* deviceName = "";
    };

    ThingsBoardClient(DeviceSettings& settings, EnergyAccumulator& energy);

    void begin(const Options& options);
    void update();

    bool publishTelemetry(const Telemetry& telemetry);
    bool publishHeartbeat(bool meterOk, uint32_t uptimeS, int rssi,
                          uint32_t freeHeap);

    /// Forca a reconexao de Wi-Fi/MQTT (comando serial 'w').
    void requestReconnect();

    bool wifiConnected() const;
    bool mqttConnected();

    int rssi() const;
    const char* ipAddress() const { return ip_; }
    uint32_t publishCount() const { return publishCount_; }

private:
    void connectMqtt();
    void handleMessage(char* topic, uint8_t* payload, unsigned int length);
    void handleRpc(const char* requestId, const uint8_t* payload,
                   unsigned int length);
    void handleSharedAttributes(const uint8_t* payload, unsigned int length);

    void publishAttributes();
    void publishOnline(bool online);
    void sendRpcResponse(const char* requestId, JsonDocument& doc);
    void sendRpcError(const char* requestId, const char* error);

    static void callbackThunk(char* topic, uint8_t* payload,
                              unsigned int length);

    static ThingsBoardClient* instance_;

    Options options_;
    DeviceSettings& settings_;
    EnergyAccumulator& energy_;

#if SM_TB_USE_TLS
    WiFiClientSecure net_;
#else
    WiFiClient net_;
#endif
    PubSubClient mqtt_;

    char ip_[16] = "0.0.0.0";
    char mac_[18] = "00:00:00:00:00:00";
    char hostname_[32] = "smart-meter";
    char clientId_[96] = {};
    char willTopic_[48] = {};
    char topic_[96] = {};
    char payload_[app::kJsonBufferSize] = {};

    Telemetry lastTelemetry_ = {};
    bool hasTelemetry_ = false;

    bool wifiWasConnected_ = false;
    bool mqttWasConnected_ = false;

    uint32_t lastWifiAttemptMs_ = 0;
    uint32_t lastMqttAttemptMs_ = 0;
    uint32_t mqttBackoffMs_ = app::kMqttMinBackoffMs;
    uint32_t lastPublishFailLogMs_ = 0;
    uint32_t publishCount_ = 0;

    bool rebootRequested_ = false;
    uint32_t rebootAtMs_ = 0;
};

}  // namespace sm
