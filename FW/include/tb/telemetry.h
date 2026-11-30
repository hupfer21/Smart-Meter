#pragma once

#include <cstddef>
#include <cstdint>

namespace sm
{

/// Snapshot normalizado das medicoes, pronto para publicar no ThingsBoard.
struct Telemetry
{
    float voltage[3] = {};              // V RMS
    float current[3] = {};              // A RMS
    float currentNeutral = 0.0f;        // A RMS

    float activePower[3] = {};          // W
    float activePowerTotal = 0.0f;      // W
    float reactivePower[3] = {};        // var
    float reactivePowerTotal = 0.0f;    // var
    float apparentPower[3] = {};        // VA
    float apparentPowerTotal = 0.0f;    // VA

    float powerFactor[3] = {};          // -1..1
    float powerFactorTotal = 0.0f;      // -1..1

    float frequency = 0.0f;             // Hz
    float temperature = 0.0f;           // C

    float thdVoltage[3] = {};           // %
    float thdCurrent[3] = {};           // %

    float energyImportKwh = 0.0f;
    float energyExportKwh = 0.0f;
    float energyReactiveImportKvarh = 0.0f;
    float energyReactiveExportKvarh = 0.0f;

    bool phaseOn[3] = {};               // tensao acima do limiar
    bool voltageSag = false;
    bool phaseLoss = false;
    bool meterOk = false;

    uint32_t sample = 0;
    uint32_t uptimeS = 0;
    uint32_t freeHeap = 0;
    int rssi = 0;

    uint16_t sysStatus0 = 0;
    uint16_t sysStatus1 = 0;
    uint16_t enStatus0 = 0;
    uint16_t enStatus1 = 0;
};

/// Serializa a telemetria completa. Retorna 0 se o buffer for pequeno demais.
size_t buildTelemetryJson(const Telemetry& telemetry, char* out, size_t capacity);

/// Heartbeat enviado quando o medidor nao esta respondendo.
size_t buildHeartbeatJson(bool meterOk, uint32_t uptimeS, int rssi,
                          uint32_t freeHeap, char* out, size_t capacity);

}  // namespace sm
