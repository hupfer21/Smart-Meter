#pragma once

#include <Arduino.h>
#include <SPI.h>

#include "atm90e36_regs.h"

namespace sm
{

/**
 * Driver minimo do medidor trifasico ATM90E36 (SPI).
 *
 * Responsabilidades desta etapa:
 *  - controlar PM0/PM1 (modo normal / idle);
 *  - identificar o chip lendo registradores com valores de fabrica;
 *  - aplicar soft reset e configurar os registradores 0x31..0x3A com o
 *    checksum CS0 (0x3B), habilitando a medicao;
 *  - ler tensao, corrente, potencia, fator de potencia, frequencia e
 *    temperatura.
 *
 * A calibracao (Ugain/Igain/offset) fica para uma etapa posterior; os
 * valores de fabrica sao mantidos.
 */
class Atm90e36
{
public:
    /// Pinos usados pelo driver (todos do lado do MCU).
    struct Pins
    {
        uint8_t sclk;
        uint8_t miso;
        uint8_t mosi;
        uint8_t cs;
        uint8_t pm0;
        uint8_t pm1;
    };

    /// Resultado do probe (identificacao do chip por leitura de registradores).
    struct ProbeInfo
    {
        bool ok = false;
        uint32_t clockHz = 0;
        uint8_t spiMode = 0;
        uint16_t sysStatus0 = 0;
        uint16_t mmode0 = 0;
        uint16_t mmode1 = 0;
        uint16_t plconstH = 0;
        uint16_t plconstL = 0;
        uint16_t ugainA = 0;
        uint16_t igainA = 0;
    };

    /// Resultado completo da inicializacao.
    struct InitInfo
    {
        ProbeInfo probe;
        bool resetDone = false;
        bool configDone = false;
        bool checksumOk = false;
        bool checksumFallback = false;
        uint16_t cs0Calculated = 0;
        uint16_t cs0Readback = 0;
        uint16_t mmode0Readback = 0;
        uint16_t sysStatus0 = 0;
    };

    /// Valores configurados em 0x31..0x3A (defaults de fabrica).
    struct Config
    {
        uint16_t plConstH = atm90e36::kDefaultPlConstH;
        uint16_t plConstL = atm90e36::kDefaultPlConstL;
        uint16_t mmode0 = atm90e36::kDefaultMMode0;
        uint16_t mmode1 = atm90e36::kDefaultMMode1;
        uint16_t pStartTh = 0;
        uint16_t qStartTh = 0;
        uint16_t sStartTh = 0;
        uint16_t pPhaseTh = 0;
        uint16_t qPhaseTh = 0;
        uint16_t sPhaseTh = 0;
    };

    /// Medicoes instantaneas (medias internas do chip, ~3 Hz).
    struct Measurements
    {
        uint16_t urms[3] = {};      // 0.01 V por LSB
        uint16_t irms[3] = {};      // 0.001 A por LSB
        uint16_t irmsN0 = 0;        // neutro calculado, 0.001 A
        uint16_t irmsN1 = 0;        // neutro amostrado, 0.001 A
        int16_t pmean[3] = {};      // 1 W por LSB
        int16_t pmeanTotal = 0;     // 4 W por LSB
        int16_t qmean[3] = {};      // 1 var por LSB
        int16_t qmeanTotal = 0;     // 4 var por LSB
        uint16_t smean[3] = {};     // 1 VA por LSB
        uint16_t smeanTotal = 0;    // 4 VA por LSB
        int16_t pf[3] = {};         // 0.001
        int16_t pfTotal = 0;        // 0.001
        int16_t pangle[3] = {};     // 0.1 grau
        uint16_t frequency = 0;     // 0.01 Hz
        int16_t temperature = 0;    // 1 C
        uint16_t thdU[3] = {};      // 0.01 %
        uint16_t thdI[3] = {};      // 0.01 %
        uint16_t sysStatus0 = 0;
        uint16_t sysStatus1 = 0;
        uint16_t enStatus0 = 0;
        uint16_t enStatus1 = 0;
        bool readOk = false;
    };

    explicit Atm90e36(const Pins& pins);

    /// Configura os GPIOs, sobe o SPI e coloca o chip em modo normal.
    void begin();

    /// Procura uma combinacao de clock/modo SPI que identifique o chip.
    ProbeInfo probe();

    /// Probe + soft reset + configuracao + checksum. Deve ser chamado apos begin().
    InitInfo init(const Config& config);
    InitInfo init();

    /// Le o conjunto de medicoes. Le tambem (e limpa) SysStatus0/1.
    Measurements readMeasurements();

    uint16_t readReg(uint16_t address);
    void writeReg(uint16_t address, uint16_t value);
    void softReset();

    /// Checksum CS0/CS1/CS2/CS3: low = soma dos bytes, high = XOR dos bytes.
    static uint16_t computeChecksum(const uint16_t* registers, size_t count);

    /// Registrador + valor esperado usado no teste de estresse do SPI.
    struct StressReg
    {
        uint16_t address;
        uint16_t expected;
    };

    /// Estatisticas de uma rodada do teste de estresse.
    struct StressResult
    {
        uint32_t clockHz = 0;
        uint8_t mode = 0;
        uint32_t iterations = 0;
        uint32_t reads = 0;
        uint32_t mismatches = 0;
        uint32_t maxConsecutive = 0;
        uint32_t txMinUs = 0xFFFFFFFFu;
        uint32_t txMaxUs = 0;
        bool anyBad = false;
        uint16_t badAddress = 0;
        uint16_t badExpected = 0;
        uint16_t badActual = 0;
    };

    /// Le repetidamente os registradores indicados e compara com os valores
    /// esperados. Restaura o clock/modo anterior ao terminar.
    StressResult stressSpi(const StressReg* regs, size_t count, uint32_t clockHz,
                           uint8_t mode, uint32_t iterations);

    uint32_t clockHz() const { return clockHz_; }
    uint8_t spiMode() const { return spiMode_; }
    bool ready() const { return ready_; }

private:
    bool tryProbe(uint32_t clockHz, uint8_t mode, ProbeInfo& info);
    void selectSpi(uint32_t clockHz, uint8_t mode);

    Pins pins_;
    uint32_t clockHz_ = atm90e36::kSpiClockHz;
    uint8_t spiMode_ = SPI_MODE0;
    bool ready_ = false;
};

}  // namespace sm
