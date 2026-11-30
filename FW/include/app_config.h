#pragma once

#include <cstddef>
#include <cstdint>

/**
 * Configuracao de compilacao do firmware Smart Meter.
 *
 * As credenciais ficam em include/secrets.h (nao versionado). Se o arquivo
 * ainda nao existir, os valores abaixo sao usados apenas para permitir a
 * compilacao; o firmware avisa no log que a configuracao esta incompleta.
 */
#if __has_include("secrets.h")
#include "secrets.h"
#define SM_HAS_SECRETS 1
#else
#define SM_HAS_SECRETS 0
#warning \
    "include/secrets.h nao encontrado: copie secrets.example.h para secrets.h e preencha Wi-Fi/ThingsBoard."
#define SM_WIFI_SSID "CHANGE_ME"
#define SM_WIFI_PASSWORD "CHANGE_ME"
#define SM_TB_HOST "thingsboard.cloud"
#define SM_TB_PORT 1883
#define SM_TB_TOKEN "CHANGE_ME"
#endif

#ifndef SM_TB_USE_TLS
#define SM_TB_USE_TLS 0
#endif

#ifndef SMART_METER_FW_VERSION
#define SMART_METER_FW_VERSION "0.2.0-tb"
#endif

/// 1 = imprime o JSON de telemetria na UART a cada publicacao.
#ifndef SM_DEBUG_TELEMETRY
#define SM_DEBUG_TELEMETRY 0
#endif

namespace app
{

constexpr char kFirmwareVersion[] = SMART_METER_FW_VERSION;

// --- Amostragem --------------------------------------------------------------
constexpr uint32_t kMeasureIntervalMs = 1000;     // leitura do ATM90E36
constexpr uint32_t kMeterRetryIntervalMs = 5000;  // nova tentativa se falhar
constexpr uint32_t kSerialStatusIntervalMs = 10000;

// --- Wi-Fi / MQTT ------------------------------------------------------------
constexpr uint32_t kWifiRetryIntervalMs = 15000;
constexpr uint32_t kMqttMinBackoffMs = 2000;
constexpr uint32_t kMqttMaxBackoffMs = 30000;
constexpr uint16_t kMqttKeepAliveS = 30;
constexpr uint16_t kMqttSocketTimeoutS = 5;
constexpr size_t kMqttBufferSize = 2048;
constexpr size_t kJsonBufferSize = 1536;

// --- ThingsBoard -------------------------------------------------------------
constexpr char kTelemetryTopic[] = "v1/devices/me/telemetry";
constexpr char kAttributesTopic[] = "v1/devices/me/attributes";
constexpr char kRpcRequestTopic[] = "v1/devices/me/rpc/request/+";
constexpr char kRpcRequestPrefix[] = "v1/devices/me/rpc/request/";
constexpr char kRpcResponsePrefix[] = "v1/devices/me/rpc/response/";
constexpr char kWillPayload[] = "{\"online\":false}";

// --- Configuracao remota (shared attributes / RPC) ---------------------------
constexpr uint32_t kDefaultTelemetryIntervalS = 5;
constexpr uint32_t kMinTelemetryIntervalS = 1;
constexpr uint32_t kMaxTelemetryIntervalS = 3600;

constexpr float kDefaultPhaseThresholdV = 30.0f;
constexpr float kMinPhaseThresholdV = 1.0f;
constexpr float kMaxPhaseThresholdV = 1000.0f;

// --- Energia acumulada -------------------------------------------------------
/// A energia e integrada pelo firmware a partir de P/Q totais e persistida
/// na NVS a cada 5 min (e no reboot por RPC).
constexpr uint32_t kEnergySaveIntervalMs = 300000;

}  // namespace app
