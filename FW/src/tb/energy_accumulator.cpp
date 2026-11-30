#include "tb/energy_accumulator.h"

#include <Arduino.h>
#include <cmath>

#include "app_config.h"

namespace sm
{

namespace
{

constexpr char kNamespace[] = "sm_energy";
constexpr char kKeyImportWh[] = "imp_wh";
constexpr char kKeyExportWh[] = "exp_wh";
constexpr char kKeyImportVarh[] = "imp_varh";
constexpr char kKeyExportVarh[] = "exp_varh";
constexpr uint32_t kMaxIntegrationDtMs = 5000;

}  // namespace

void EnergyAccumulator::begin()
{
    ready_ = prefs_.begin(kNamespace, false);

    importWh_ = prefs_.getFloat(kKeyImportWh, 0.0f);
    exportWh_ = prefs_.getFloat(kKeyExportWh, 0.0f);
    importVarh_ = prefs_.getFloat(kKeyImportVarh, 0.0f);
    exportVarh_ = prefs_.getFloat(kKeyExportVarh, 0.0f);

    lastSaveMs_ = millis();

    Serial.printf(
        "[ENERGY] Restaurado: import %.3f kWh | export %.3f kWh | "
        "kvarh %.3f/%.3f%s\r\n",
        importKwh(), exportKwh(), reactiveImportKvarh(), reactiveExportKvarh(),
        ready_ ? "" : " (NVS indisponivel)");
}

void EnergyAccumulator::update(float activePowerW, float reactivePowerVar,
                               uint32_t nowMs)
{
    if (!std::isfinite(activePowerW) || !std::isfinite(reactivePowerVar))
        return;

    if (!hasLast_)
    {
        lastMs_ = nowMs;
        hasLast_ = true;
        return;
    }

    uint32_t dtMs = nowMs - lastMs_;
    lastMs_ = nowMs;

    if (dtMs == 0)
        return;

    if (dtMs > kMaxIntegrationDtMs)
        dtMs = kMaxIntegrationDtMs;

    const double dtHours = static_cast<double>(dtMs) / 3600000.0;
    const double activeWh = static_cast<double>(activePowerW) * dtHours;
    const double reactiveVarh = static_cast<double>(reactivePowerVar) * dtHours;

    if (activeWh >= 0.0)
        importWh_ += activeWh;
    else
        exportWh_ -= activeWh;

    if (reactiveVarh >= 0.0)
        importVarh_ += reactiveVarh;
    else
        exportVarh_ -= reactiveVarh;

    dirty_ = true;
}

void EnergyAccumulator::task(uint32_t nowMs)
{
    if (!dirty_)
        return;

    if (nowMs - lastSaveMs_ < app::kEnergySaveIntervalMs)
        return;

    save();
}

void EnergyAccumulator::flush()
{
    if (!dirty_)
        return;

    save();
}

void EnergyAccumulator::save()
{
    lastSaveMs_ = millis();
    dirty_ = false;

    if (!ready_)
        return;

    prefs_.putFloat(kKeyImportWh, static_cast<float>(importWh_));
    prefs_.putFloat(kKeyExportWh, static_cast<float>(exportWh_));
    prefs_.putFloat(kKeyImportVarh, static_cast<float>(importVarh_));
    prefs_.putFloat(kKeyExportVarh, static_cast<float>(exportVarh_));
}

void EnergyAccumulator::reset()
{
    importWh_ = 0.0;
    exportWh_ = 0.0;
    importVarh_ = 0.0;
    exportVarh_ = 0.0;
    dirty_ = true;
    resetTiming();
    save();

    Serial.println("[ENERGY] Acumuladores zerados");
}

void EnergyAccumulator::resetTiming()
{
    hasLast_ = false;
}

}  // namespace sm
