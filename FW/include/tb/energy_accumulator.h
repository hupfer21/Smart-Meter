#pragma once

#include <Preferences.h>
#include <cstdint>

namespace sm
{

/**
 * Energia acumulada pelo firmware.
 *
 * O ATM90E36 tem registradores de energia, mas eles sao read/clear e a
 * unidade depende do PL_constant. Para o dashboard, a energia e integrada a
 * partir de Ptotal/Qtotal (W/var) a cada amostra e persistida na NVS.
 *
 * A precisao acompanha a calibracao de potencia: com os ganhos de fabrica os
 * valores sao indicativos, nao fiscais.
 */
class EnergyAccumulator
{
public:
    void begin();

    /// Integra uma amostra. dt e limitado a 5 s para nao gerar saltos apos
    /// uma pausa (reconexao/retry do medidor).
    void update(float activePowerW, float reactivePowerVar, uint32_t nowMs);

    /// Grava na NVS quando passou kEnergySaveIntervalMs desde a ultima grava.
    void task(uint32_t nowMs);

    /// Forca a gravacao na NVS (usar antes de reboot controlado).
    void flush();

    /// Zera os acumuladores e grava na NVS.
    void reset();

    /// Reinicia a base de tempo (usar ao reinicializar o medidor).
    void resetTiming();

    double importKwh() const { return importWh_ / 1000.0; }
    double exportKwh() const { return exportWh_ / 1000.0; }
    double reactiveImportKvarh() const { return importVarh_ / 1000.0; }
    double reactiveExportKvarh() const { return exportVarh_ / 1000.0; }

private:
    void save();

    Preferences prefs_;
    double importWh_ = 0.0;
    double exportWh_ = 0.0;
    double importVarh_ = 0.0;
    double exportVarh_ = 0.0;

    uint32_t lastMs_ = 0;
    uint32_t lastSaveMs_ = 0;
    bool hasLast_ = false;
    bool dirty_ = false;
    bool ready_ = false;
};

}  // namespace sm
