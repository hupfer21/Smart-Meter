#include "atm90e36.h"

namespace sm
{

namespace
{

constexpr size_t kConfigRegisterCount = 10;  // 0x31..0x3A

struct SpiCandidate
{
    uint32_t clockHz;
    uint8_t mode;
};

// O datasheet exige tCLH >= 5T+10 ns (~315 ns) e tCLL >= 2T+10 ns (~132 ns)
// com fsys = 16.384 MHz. No modo 0 com 50% de duty, 1 MHz e o limite seguro.
// As demais combinacoes sao tentativas de recuperacao.
constexpr SpiCandidate kSpiCandidates[] = {
    {1000000, SPI_MODE0},
    {500000, SPI_MODE0},
    {250000, SPI_MODE0},
    {125000, SPI_MODE0},
    {100000, SPI_MODE0},
    {1000000, SPI_MODE3},
    {500000, SPI_MODE3},
    {250000, SPI_MODE3},
};

bool plausibleIdentity(const Atm90e36::ProbeInfo& info)
{
    // Valores de fabrica que devem sobreviver a maior parte das configuracoes.
    return info.mmode0 == atm90e36::kDefaultMMode0 ||
           info.plconstH == atm90e36::kDefaultPlConstH ||
           info.ugainA == atm90e36::kDefaultUgainA;
}

}  // namespace

Atm90e36::Atm90e36(const Pins& pins) : pins_(pins) {}

void Atm90e36::begin()
{
    // CS inativo antes de qualquer transacao.
    pinMode(pins_.cs, OUTPUT);
    digitalWrite(pins_.cs, HIGH);

    // PM1:PM0 = 11 -> modo normal. Como o opto inverte, GPIO alto = PM alto.
    // Os pull-ups de 10k no lado isolado ja mantem modo normal em high-Z.
    pinMode(pins_.pm0, OUTPUT);
    pinMode(pins_.pm1, OUTPUT);
    digitalWrite(pins_.pm0, HIGH);
    digitalWrite(pins_.pm1, HIGH);

    // SS gerenciado manualmente (passamos -1).
    SPI.begin(pins_.sclk, pins_.miso, pins_.mosi);

    // T1 (5..40 ms) apos o power-on / saida do modo idle.
    delay(50);
}

Atm90e36::ProbeInfo Atm90e36::probe()
{
    ProbeInfo last{};
    bool haveLast = false;

    for (const SpiCandidate& candidate : kSpiCandidates)
    {
        ProbeInfo info{};
        info.clockHz = candidate.clockHz;
        info.spiMode = candidate.mode;
        info.ok = tryProbe(candidate.clockHz, candidate.mode, info);

        if (info.ok)
        {
            clockHz_ = candidate.clockHz;
            spiMode_ = candidate.mode;
            return info;
        }

        // Guarda a primeira tentativa (1 MHz, modo 0) para diagnostico.
        if (!haveLast)
        {
            last = info;
            haveLast = true;
        }
    }

    return last;
}

bool Atm90e36::tryProbe(uint32_t clockHz, uint8_t mode, ProbeInfo& info)
{
    const uint32_t previousClock = clockHz_;
    const uint8_t previousMode = spiMode_;
    selectSpi(clockHz, mode);

    const uint16_t mmode0a = readReg(atm90e36::kRegMMode0);
    const uint16_t mmode0b = readReg(atm90e36::kRegMMode0);

    info.mmode0 = mmode0a;
    info.mmode1 = readReg(atm90e36::kRegMMode1);
    info.plconstH = readReg(atm90e36::kRegPlConstH);
    info.plconstL = readReg(atm90e36::kRegPlConstL);
    info.ugainA = readReg(atm90e36::kRegUgainA);
    info.igainA = readReg(atm90e36::kRegIgainA);
    info.sysStatus0 = readReg(atm90e36::kRegSysStatus0);

    // Leitura estavel, nao 0x0000/0xFFFF e com pelo menos um valor de fabrica.
    const bool stable = (mmode0a == mmode0b) && mmode0a != 0x0000 && mmode0a != 0xFFFF;
    const bool ok = stable && plausibleIdentity(info);

    selectSpi(previousClock, previousMode);
    return ok;
}

void Atm90e36::selectSpi(uint32_t clockHz, uint8_t mode)
{
    clockHz_ = clockHz;
    spiMode_ = mode;
}

Atm90e36::InitInfo Atm90e36::init()
{
    return init(Config{});
}

Atm90e36::InitInfo Atm90e36::init(const Config& config)
{
    InitInfo info;
    info.probe = probe();

    if (!info.probe.ok)
    {
        ready_ = false;
        return info;
    }

    softReset();
    delay(60);  // T1 apos reset: 5..40 ms
    info.resetDone = true;

    // Confirma que o chip voltou a responder.
    const uint16_t mmodeAfterReset = readReg(atm90e36::kRegMMode0);
    if (mmodeAfterReset == 0x0000 || mmodeAfterReset == 0xFFFF)
    {
        info.resetDone = false;
        ready_ = false;
        return info;
    }

    const uint16_t registers[kConfigRegisterCount] = {
        config.plConstH,  config.plConstL, config.mmode0,   config.mmode1,
        config.pStartTh,  config.qStartTh, config.sStartTh, config.pPhaseTh,
        config.qPhaseTh,  config.sPhaseTh,
    };

    // 5678H reseta os registradores associados e permite reprograma-los.
    const auto programConfig = [this, &registers]() -> uint16_t {
        writeReg(atm90e36::kRegConfigStart, atm90e36::kStartCalibration);
        delay(2);

        for (size_t i = 0; i < kConfigRegisterCount; ++i)
            writeReg(atm90e36::kRegPlConstH + i, registers[i]);

        const uint16_t cs0 = computeChecksum(registers, kConfigRegisterCount);
        writeReg(atm90e36::kRegCS0, cs0);
        return cs0;
    };

    info.cs0Calculated = programConfig();
    delay(2);

    // 8765H liga a medicao com supervisao de checksum.
    writeReg(atm90e36::kRegConfigStart, atm90e36::kStartOperation);
    delay(10);

    info.sysStatus0 = readReg(atm90e36::kRegSysStatus0);
    info.checksumOk = (info.sysStatus0 & atm90e36::kSysStatus0Cs0Err) == 0;
    info.cs0Readback = readReg(atm90e36::kRegCS0);
    info.mmode0Readback = readReg(atm90e36::kRegMMode0);
    info.configDone = true;

    if (!info.checksumOk)
    {
        // Nao deixa o medidor parado por causa do checksum: volta para 5678H
        // (medicao ativa, sem supervisao) e reprograma a configuracao.
        programConfig();
        delay(2);
        info.checksumFallback = true;
        info.mmode0Readback = readReg(atm90e36::kRegMMode0);
        info.sysStatus0 = readReg(atm90e36::kRegSysStatus0);
    }

    ready_ = true;
    return info;
}

void Atm90e36::softReset()
{
    writeReg(atm90e36::kRegSoftReset, atm90e36::kSoftResetMagic);
}

uint16_t Atm90e36::readReg(uint16_t address)
{
    const uint16_t command =
        static_cast<uint16_t>(0x8000U | (address & 0x03FFU));

    SPI.beginTransaction(SPISettings(clockHz_, MSBFIRST, spiMode_));
    digitalWrite(pins_.cs, LOW);
    delayMicroseconds(1);  // tCSS

    SPI.transfer16(command);
    delayMicroseconds(4);  // tempo para o dado ficar valido no SDO

    const uint16_t value = SPI.transfer16(0xFFFF);

    delayMicroseconds(1);  // tCSD
    digitalWrite(pins_.cs, HIGH);
    SPI.endTransaction();
    delayMicroseconds(1);  // tCSH

    return value;
}

void Atm90e36::writeReg(uint16_t address, uint16_t value)
{
    const uint16_t command =
        static_cast<uint16_t>(address & 0x03FFU);

    SPI.beginTransaction(SPISettings(clockHz_, MSBFIRST, spiMode_));
    digitalWrite(pins_.cs, LOW);
    delayMicroseconds(1);  // tCSS

    SPI.transfer16(command);
    delayMicroseconds(1);
    SPI.transfer16(value);

    delayMicroseconds(1);  // tCSD
    digitalWrite(pins_.cs, HIGH);
    SPI.endTransaction();
    delayMicroseconds(1);  // tCSH
}

Atm90e36::Measurements Atm90e36::readMeasurements()
{
    Measurements m;

    m.urms[0] = readReg(atm90e36::kRegUrmsA);
    m.urms[1] = readReg(atm90e36::kRegUrmsB);
    m.urms[2] = readReg(atm90e36::kRegUrmsC);

    m.irms[0] = readReg(atm90e36::kRegIrmsA);
    m.irms[1] = readReg(atm90e36::kRegIrmsB);
    m.irms[2] = readReg(atm90e36::kRegIrmsC);
    m.irmsN0 = readReg(atm90e36::kRegIrmsN0);
    m.irmsN1 = readReg(atm90e36::kRegIrmsN1);

    m.pmean[0] = static_cast<int16_t>(readReg(atm90e36::kRegPmeanA));
    m.pmean[1] = static_cast<int16_t>(readReg(atm90e36::kRegPmeanB));
    m.pmean[2] = static_cast<int16_t>(readReg(atm90e36::kRegPmeanC));
    m.pmeanTotal = static_cast<int16_t>(readReg(atm90e36::kRegPmeanT));

    m.qmean[0] = static_cast<int16_t>(readReg(atm90e36::kRegQmeanA));
    m.qmean[1] = static_cast<int16_t>(readReg(atm90e36::kRegQmeanB));
    m.qmean[2] = static_cast<int16_t>(readReg(atm90e36::kRegQmeanC));
    m.qmeanTotal = static_cast<int16_t>(readReg(atm90e36::kRegQmeanT));

    m.smean[0] = readReg(atm90e36::kRegSmeanA);
    m.smean[1] = readReg(atm90e36::kRegSmeanB);
    m.smean[2] = readReg(atm90e36::kRegSmeanC);
    m.smeanTotal = readReg(atm90e36::kRegSAmeanT);

    m.pf[0] = static_cast<int16_t>(readReg(atm90e36::kRegPFmeanA));
    m.pf[1] = static_cast<int16_t>(readReg(atm90e36::kRegPFmeanB));
    m.pf[2] = static_cast<int16_t>(readReg(atm90e36::kRegPFmeanC));
    m.pfTotal = static_cast<int16_t>(readReg(atm90e36::kRegPFmeanT));

    m.pangle[0] = static_cast<int16_t>(readReg(atm90e36::kRegPAngleA));
    m.pangle[1] = static_cast<int16_t>(readReg(atm90e36::kRegPAngleB));
    m.pangle[2] = static_cast<int16_t>(readReg(atm90e36::kRegPAngleC));

    m.frequency = readReg(atm90e36::kRegFreq);
    m.temperature = static_cast<int16_t>(readReg(atm90e36::kRegTemp));

    m.thdU[0] = readReg(atm90e36::kRegTHDNUA);
    m.thdU[1] = readReg(atm90e36::kRegTHDNUB);
    m.thdU[2] = readReg(atm90e36::kRegTHDNUC);
    m.thdI[0] = readReg(atm90e36::kRegTHDNIA);
    m.thdI[1] = readReg(atm90e36::kRegTHDNIB);
    m.thdI[2] = readReg(atm90e36::kRegTHDNIC);

    // Status sao read/clear: a leitura limpa os eventos capturados.
    m.sysStatus0 = readReg(atm90e36::kRegSysStatus0);
    m.sysStatus1 = readReg(atm90e36::kRegSysStatus1);
    m.enStatus0 = readReg(atm90e36::kRegEnStatus0);
    m.enStatus1 = readReg(atm90e36::kRegEnStatus1);

    m.readOk = !(m.urms[0] == 0xFFFF && m.urms[1] == 0xFFFF &&
                 m.urms[2] == 0xFFFF && m.frequency == 0xFFFF);

    return m;
}

uint16_t Atm90e36::computeChecksum(const uint16_t* registers, size_t count)
{
    uint8_t sum = 0;
    uint8_t xorValue = 0;

    for (size_t i = 0; i < count; ++i)
    {
        const uint8_t high = static_cast<uint8_t>(registers[i] >> 8);
        const uint8_t low = static_cast<uint8_t>(registers[i] & 0xFFU);

        sum = static_cast<uint8_t>(sum + high + low);
        xorValue = static_cast<uint8_t>(xorValue ^ high ^ low);
    }

    return static_cast<uint16_t>((static_cast<uint16_t>(xorValue) << 8) | sum);
}

Atm90e36::StressResult Atm90e36::stressSpi(const StressReg* regs, size_t count,
                                           uint32_t clockHz, uint8_t mode,
                                           uint32_t iterations)
{
    StressResult result;
    result.clockHz = clockHz;
    result.mode = mode;
    result.iterations = iterations;

    const uint32_t previousClock = clockHz_;
    const uint8_t previousMode = spiMode_;
    selectSpi(clockHz, mode);

    uint32_t consecutive = 0;

    for (uint32_t it = 0; it < iterations; ++it)
    {
        for (size_t i = 0; i < count; ++i)
        {
            const uint32_t started = micros();
            const uint16_t value = readReg(regs[i].address);
            const uint32_t elapsed = micros() - started;

            ++result.reads;
            if (elapsed < result.txMinUs)
                result.txMinUs = elapsed;
            if (elapsed > result.txMaxUs)
                result.txMaxUs = elapsed;

            if (value != regs[i].expected)
            {
                ++result.mismatches;
                ++consecutive;

                if (consecutive > result.maxConsecutive)
                    result.maxConsecutive = consecutive;

                if (!result.anyBad)
                {
                    result.anyBad = true;
                    result.badAddress = regs[i].address;
                    result.badExpected = regs[i].expected;
                    result.badActual = value;
                }
            }
            else
            {
                consecutive = 0;
            }
        }
    }

    if (result.txMinUs == 0xFFFFFFFFu)
        result.txMinUs = 0;

    selectSpi(previousClock, previousMode);
    return result;
}

}  // namespace sm
