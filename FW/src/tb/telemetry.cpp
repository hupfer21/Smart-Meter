#include "tb/telemetry.h"

#include <ArduinoJson.h>
#include <math.h>

namespace sm
{

namespace
{

float safe(float value)
{
    return isfinite(value) ? value : 0.0f;
}

float round1(float value)
{
    return roundf(safe(value) * 10.0f) / 10.0f;
}

float round2(float value)
{
    return roundf(safe(value) * 100.0f) / 100.0f;
}

float round3(float value)
{
    return roundf(safe(value) * 1000.0f) / 1000.0f;
}

int32_t roundInt(float value)
{
    return static_cast<int32_t>(lroundf(safe(value)));
}

size_t serializeDoc(JsonDocument& doc, char* out, size_t capacity)
{
    const size_t needed = measureJson(doc);
    if (needed + 1 > capacity)
        return 0;

    return serializeJson(doc, out, capacity);
}

}  // namespace

size_t buildTelemetryJson(const Telemetry& t, char* out, size_t capacity)
{
    JsonDocument doc;

    doc["voltage_a"] = round2(t.voltage[0]);
    doc["voltage_b"] = round2(t.voltage[1]);
    doc["voltage_c"] = round2(t.voltage[2]);

    doc["current_a"] = round3(t.current[0]);
    doc["current_b"] = round3(t.current[1]);
    doc["current_c"] = round3(t.current[2]);
    doc["current_n"] = round3(t.currentNeutral);

    doc["active_power_a"] = roundInt(t.activePower[0]);
    doc["active_power_b"] = roundInt(t.activePower[1]);
    doc["active_power_c"] = roundInt(t.activePower[2]);
    doc["active_power_total"] = roundInt(t.activePowerTotal);

    doc["reactive_power_a"] = roundInt(t.reactivePower[0]);
    doc["reactive_power_b"] = roundInt(t.reactivePower[1]);
    doc["reactive_power_c"] = roundInt(t.reactivePower[2]);
    doc["reactive_power_total"] = roundInt(t.reactivePowerTotal);

    doc["apparent_power_a"] = roundInt(t.apparentPower[0]);
    doc["apparent_power_b"] = roundInt(t.apparentPower[1]);
    doc["apparent_power_c"] = roundInt(t.apparentPower[2]);
    doc["apparent_power_total"] = roundInt(t.apparentPowerTotal);

    doc["power_factor_a"] = round3(t.powerFactor[0]);
    doc["power_factor_b"] = round3(t.powerFactor[1]);
    doc["power_factor_c"] = round3(t.powerFactor[2]);
    doc["power_factor_total"] = round3(t.powerFactorTotal);

    doc["frequency"] = round2(t.frequency);
    doc["temperature"] = round1(t.temperature);

    doc["thd_voltage_a"] = round2(t.thdVoltage[0]);
    doc["thd_voltage_b"] = round2(t.thdVoltage[1]);
    doc["thd_voltage_c"] = round2(t.thdVoltage[2]);
    doc["thd_current_a"] = round2(t.thdCurrent[0]);
    doc["thd_current_b"] = round2(t.thdCurrent[1]);
    doc["thd_current_c"] = round2(t.thdCurrent[2]);

    doc["energy_import_kwh"] = round3(t.energyImportKwh);
    doc["energy_export_kwh"] = round3(t.energyExportKwh);
    doc["energy_reactive_import_kvarh"] = round3(t.energyReactiveImportKvarh);
    doc["energy_reactive_export_kvarh"] = round3(t.energyReactiveExportKvarh);

    doc["phase_a_on"] = t.phaseOn[0];
    doc["phase_b_on"] = t.phaseOn[1];
    doc["phase_c_on"] = t.phaseOn[2];
    doc["voltage_sag"] = t.voltageSag;
    doc["phase_loss"] = t.phaseLoss;
    doc["meter_ok"] = t.meterOk;

    doc["sample"] = t.sample;
    doc["uptime_s"] = t.uptimeS;
    doc["wifi_rssi"] = t.rssi;
    doc["free_heap"] = t.freeHeap;

    doc["sys_status0"] = t.sysStatus0;
    doc["sys_status1"] = t.sysStatus1;
    doc["en_status0"] = t.enStatus0;
    doc["en_status1"] = t.enStatus1;

    return serializeDoc(doc, out, capacity);
}

size_t buildHeartbeatJson(bool meterOk, uint32_t uptimeS, int rssi,
                          uint32_t freeHeap, char* out, size_t capacity)
{
    JsonDocument doc;

    doc["meter_ok"] = meterOk;
    doc["online"] = true;
    doc["uptime_s"] = uptimeS;
    doc["wifi_rssi"] = rssi;
    doc["free_heap"] = freeHeap;

    return serializeDoc(doc, out, capacity);
}

}  // namespace sm
