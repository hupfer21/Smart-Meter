#include "tb/device_settings.h"

#include <Arduino.h>

#include "app_config.h"

namespace sm
{

namespace
{

constexpr char kNamespace[] = "sm_cfg";
constexpr char kKeyInterval[] = "tb_interval";
constexpr char kKeyThreshold[] = "phase_thr";

}  // namespace

void DeviceSettings::begin()
{
    ready_ = prefs_.begin(kNamespace, false);

    intervalS_ = clampInterval(prefs_.getUInt(kKeyInterval, app::kDefaultTelemetryIntervalS));
    thresholdV_ = clampThreshold(prefs_.getFloat(kKeyThreshold, app::kDefaultPhaseThresholdV));

    Serial.printf("[CFG] Intervalo de telemetria: %lu s | limiar de fase: %.1f V%s\r\n",
                  static_cast<unsigned long>(intervalS_),
                  static_cast<double>(thresholdV_),
                  ready_ ? "" : " (NVS indisponivel)");
}

uint32_t DeviceSettings::clampInterval(uint32_t seconds)
{
    if (seconds < app::kMinTelemetryIntervalS)
        return app::kMinTelemetryIntervalS;
    if (seconds > app::kMaxTelemetryIntervalS)
        return app::kMaxTelemetryIntervalS;
    return seconds;
}

float DeviceSettings::clampThreshold(float volts)
{
    if (volts < app::kMinPhaseThresholdV)
        return app::kMinPhaseThresholdV;
    if (volts > app::kMaxPhaseThresholdV)
        return app::kMaxPhaseThresholdV;
    return volts;
}

bool DeviceSettings::setTelemetryIntervalS(uint32_t seconds)
{
    const uint32_t clamped = clampInterval(seconds);
    if (clamped == intervalS_)
        return false;

    intervalS_ = clamped;
    if (ready_)
        prefs_.putUInt(kKeyInterval, intervalS_);

    Serial.printf("[CFG] Novo intervalo de telemetria: %lu s\r\n",
                  static_cast<unsigned long>(intervalS_));
    return true;
}

bool DeviceSettings::setPhaseThresholdV(float volts)
{
    const float clamped = clampThreshold(volts);
    if (clamped == thresholdV_)
        return false;

    thresholdV_ = clamped;
    if (ready_)
        prefs_.putFloat(kKeyThreshold, thresholdV_);

    Serial.printf("[CFG] Novo limiar de fase: %.1f V\r\n",
                  static_cast<double>(thresholdV_));
    return true;
}

}  // namespace sm
