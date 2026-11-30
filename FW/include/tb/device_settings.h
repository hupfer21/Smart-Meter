#pragma once

#include <Preferences.h>
#include <cstdint>

namespace sm
{

/**
 * Configuracao persistente do dispositivo (NVS).
 *
 * Os valores podem ser alterados por RPC do ThingsBoard ou por shared
 * attributes, e sobrevivem a reboot/queda de energia.
 */
class DeviceSettings
{
public:
    void begin();

    uint32_t telemetryIntervalS() const { return intervalS_; }
    float phaseThresholdV() const { return thresholdV_; }

    /// Retorna true se o valor mudou (e foi gravado na NVS).
    bool setTelemetryIntervalS(uint32_t seconds);
    bool setPhaseThresholdV(float volts);

private:
    static uint32_t clampInterval(uint32_t seconds);
    static float clampThreshold(float volts);

    Preferences prefs_;
    uint32_t intervalS_ = 0;
    float thresholdV_ = 0.0f;
    bool ready_ = false;
};

}  // namespace sm
