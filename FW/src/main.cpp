/**
 * Smart Meter - firmware ESP32-S3
 *
 * Etapa atual: driver SPI do ATM90E36.
 *   - coloca o medidor em modo normal (PM1:PM0 = 11);
 *   - identifica o chip por leitura de registradores de fabrica;
 *   - aplica soft reset e configura 0x31..0x3A com checksum CS0;
 *   - le tensao, corrente, potencia, fator de potencia, frequencia e
 *     temperatura a cada 1 s e imprime na UART0 (115200 8N1).
 *
 * A UART0 sai nos pinos TXD0 (IO43) / RXD0 (IO44) e deve estar ligada ao
 * conversor USB-TTL (COM3).
 *
 * Os LEDs ficam apagados nesta etapa; serao usados depois para indicar quais
 * fases estao energizadas.
 */

#include <Arduino.h>
#include <esp_mac.h>

#include "atm90e36.h"
#include "board_pins.h"

namespace
{

constexpr uint32_t kMeasureIntervalMs = 1000;  // leitura das medicoes
constexpr uint32_t kRetryIntervalMs = 5000;    // nova tentativa se falhar
constexpr float kPhaseOnThresholdV = 30.0f;    // presenca de fase (V RMS)

constexpr sm::Atm90e36::Pins kMeterPins{
    board::kSpiSclk, board::kSpiMiso, board::kSpiMosi,
    board::kSpiCs,   board::kPm0,     board::kPm1,
};

sm::Atm90e36 g_meter(kMeterPins);

bool g_meterReady = false;
uint32_t g_lastMeasureMs = 0;
uint32_t g_lastRetryMs = 0;
uint32_t g_sample = 0;

struct StatusFlag
{
    uint16_t mask;
    const char* name;
};

constexpr StatusFlag kStatus0Flags[] = {
    {atm90e36::kSysStatus0Cs0Err, "CS0Err"},
    {atm90e36::kSysStatus0Cs1Err, "CS1Err"},
    {atm90e36::kSysStatus0Cs2Err, "CS2Err"},
    {atm90e36::kSysStatus0Cs3Err, "CS3Err"},
    {atm90e36::kSysStatus0URevWn, "URevWn"},
    {atm90e36::kSysStatus0IRevWn, "IRevWn"},
    {atm90e36::kSysStatus0SagWarn, "SagWarn"},
    {atm90e36::kSysStatus0PhaseLoseWn, "PhaseLoss"},
};

constexpr StatusFlag kStatus1Flags[] = {
    {atm90e36::kSysStatus1INOv1, "INOv1"},
    {atm90e36::kSysStatus1INOv0, "INOv0"},
    {atm90e36::kSysStatus1THDUOv, "THDUOv"},
    {atm90e36::kSysStatus1THDIOv, "THDIOv"},
    {atm90e36::kSysStatus1DFTDone, "DFTDone"},
    {atm90e36::kSysStatus1RevQchgT, "RevQchgT"},
    {atm90e36::kSysStatus1RevPchgT, "RevPchgT"},
};

constexpr StatusFlag kEnStatus0Flags[] = {
    {atm90e36::kEnStatus0TQNoload, "TQNoload"},
    {atm90e36::kEnStatus0TPNoload, "TPNoload"},
};

void printBanner()
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    Serial.println();
    Serial.println("==============================================");
    Serial.println(" Smart Meter - ESP32-S3");
    Serial.println(" ATM90E36 via SPI - diagnostico de medicoes");
    Serial.println("==============================================");
    Serial.printf(" Chip........: %s rev %u\r\n", ESP.getChipModel(),
                  static_cast<unsigned>(ESP.getChipRevision()));
    Serial.printf(" Cores.......: %u @ %u MHz\r\n",
                  static_cast<unsigned>(ESP.getChipCores()),
                  static_cast<unsigned>(getCpuFrequencyMhz()));
    Serial.printf(" Flash.......: %u MB\r\n",
                  static_cast<unsigned>(ESP.getFlashChipSize() / (1024U * 1024U)));
    Serial.printf(" MAC.........: %02X:%02X:%02X:%02X:%02X:%02X\r\n", mac[0], mac[1],
                  mac[2], mac[3], mac[4], mac[5]);
    Serial.println("----------------------------------------------");
}

void printProbe(const sm::Atm90e36::ProbeInfo& probe)
{
    Serial.printf("[ATM90E36] SPI ok: %lu Hz, modo %u\r\n",
                  static_cast<unsigned long>(probe.clockHz),
                  static_cast<unsigned>(probe.spiMode));
    Serial.printf("[ATM90E36] MMode0=0x%04X MMode1=0x%04X PLconst=0x%04X%04X\r\n",
                  probe.mmode0, probe.mmode1, probe.plconstH, probe.plconstL);
    Serial.printf("[ATM90E36] UgainA=0x%04X IgainA=0x%04X SysStatus0=0x%04X\r\n",
                  probe.ugainA, probe.igainA, probe.sysStatus0);
}

void printInit(const sm::Atm90e36::InitInfo& info)
{
    if (!info.resetDone || !info.configDone)
    {
        Serial.println("[ATM90E36] ERRO: chip parou de responder apos o soft reset.");
        return;
    }

    Serial.printf("[ATM90E36] CS0 calculado=0x%04X lido=0x%04X -> %s\r\n",
                  info.cs0Calculated, info.cs0Readback,
                  info.checksumOk ? "OK" : "ERRO");
    Serial.printf("[ATM90E36] MMode0 lido=0x%04X | %s\r\n", info.mmode0Readback,
                  info.checksumFallback
                      ? "fallback ConfigStart=0x5678 (sem checksum)"
                      : "ConfigStart=0x8765 (medindo)");
}

void printFlags(const char* label, uint16_t value, const StatusFlag* flags,
                size_t count)
{
    Serial.printf(" %-9s: 0x%04X", label, value);

    if (value == 0)
    {
        Serial.print(" (ok)");
    }
    else
    {
        for (size_t i = 0; i < count; ++i)
        {
            if ((value & flags[i].mask) != 0)
                Serial.printf(" %s", flags[i].name);
        }
    }

    Serial.print("\r\n");
}

void printMeasurements(const sm::Atm90e36::Measurements& m, uint32_t now)
{
    const float ua = static_cast<float>(m.urms[0]) / 100.0f;
    const float ub = static_cast<float>(m.urms[1]) / 100.0f;
    const float uc = static_cast<float>(m.urms[2]) / 100.0f;

    ++g_sample;

    Serial.printf("\r\n--- amostra %lu (%lu ms) ---\r\n",
                  static_cast<unsigned long>(g_sample),
                  static_cast<unsigned long>(now));

    Serial.printf(" U (V)    : A=%8.2f  B=%8.2f  C=%8.2f\r\n", ua, ub, uc);
    Serial.printf(" I (A)    : A=%8.3f  B=%8.3f  C=%8.3f   N0=%7.3f  N1=%7.3f\r\n",
                  static_cast<float>(m.irms[0]) / 1000.0f,
                  static_cast<float>(m.irms[1]) / 1000.0f,
                  static_cast<float>(m.irms[2]) / 1000.0f,
                  static_cast<float>(m.irmsN0) / 1000.0f,
                  static_cast<float>(m.irmsN1) / 1000.0f);
    Serial.printf(" P (W)    : A=%8d  B=%8d  C=%8d  | total=%9ld\r\n",
                  static_cast<int>(m.pmean[0]), static_cast<int>(m.pmean[1]),
                  static_cast<int>(m.pmean[2]),
                  static_cast<long>(m.pmeanTotal) * 4L);
    Serial.printf(" Q (var)  : A=%8d  B=%8d  C=%8d  | total=%9ld\r\n",
                  static_cast<int>(m.qmean[0]), static_cast<int>(m.qmean[1]),
                  static_cast<int>(m.qmean[2]),
                  static_cast<long>(m.qmeanTotal) * 4L);
    Serial.printf(" S (VA)   : A=%8u  B=%8u  C=%8u\r\n",
                  static_cast<unsigned>(m.smean[0]),
                  static_cast<unsigned>(m.smean[1]),
                  static_cast<unsigned>(m.smean[2]));
    Serial.printf(" PF       : A=%6.3f  B=%6.3f  C=%6.3f  | total=%6.3f\r\n",
                  static_cast<float>(m.pf[0]) / 1000.0f,
                  static_cast<float>(m.pf[1]) / 1000.0f,
                  static_cast<float>(m.pf[2]) / 1000.0f,
                  static_cast<float>(m.pfTotal) / 1000.0f);
    Serial.printf(" Ang (deg): A=%7.1f  B=%7.1f  C=%7.1f\r\n",
                  static_cast<float>(m.pangle[0]) / 10.0f,
                  static_cast<float>(m.pangle[1]) / 10.0f,
                  static_cast<float>(m.pangle[2]) / 10.0f);
    Serial.printf(" Freq     : %6.2f Hz    Temp: %d C\r\n",
                  static_cast<float>(m.frequency) / 100.0f,
                  static_cast<int>(m.temperature));
    Serial.printf(" Fases    : A=%s B=%s C=%s  (limiar %.0f V)\r\n",
                  ua >= kPhaseOnThresholdV ? "ON " : "OFF",
                  ub >= kPhaseOnThresholdV ? "ON " : "OFF",
                  uc >= kPhaseOnThresholdV ? "ON " : "OFF",
                  static_cast<double>(kPhaseOnThresholdV));

    printFlags("Status0", m.sysStatus0, kStatus0Flags,
               sizeof(kStatus0Flags) / sizeof(kStatus0Flags[0]));
    printFlags("Status1", m.sysStatus1, kStatus1Flags,
               sizeof(kStatus1Flags) / sizeof(kStatus1Flags[0]));
    printFlags("EnStatus0", m.enStatus0, kEnStatus0Flags,
               sizeof(kEnStatus0Flags) / sizeof(kEnStatus0Flags[0]));
    Serial.printf(" %-9s: 0x%04X\r\n", "EnStatus1", m.enStatus1);
}

void startMeter()
{
    Serial.println("[ATM90E36] Inicializando...");

    // Rede local de 60 Hz: seta o bit Freq60Hz do MMode0 (0x0087 -> 0x1087).
    sm::Atm90e36::Config config;
    config.mmode0 = atm90e36::kMMode0Grid60Hz;

    const sm::Atm90e36::InitInfo info = g_meter.init(config);

    if (!info.probe.ok)
    {
        Serial.println("[ATM90E36] ERRO: chip nao respondeu ao probe SPI.");
        Serial.printf(
            "[ATM90E36] Ultima leitura: MMode0=0x%04X MMode1=0x%04X "
            "PLconstH=0x%04X UgainA=0x%04X\r\n",
            info.probe.mmode0, info.probe.mmode1, info.probe.plconstH,
            info.probe.ugainA);
        Serial.println(
            "[ATM90E36] Verifique a alimentacao do lado isolado e a fiacao SPI. "
            "Nova tentativa em 5 s.");
        Serial.println(
            "[ATM90E36] Dica: leituras aleatorias (nao 0xFFFF) indicam MISO "
            "flutuando. Confira o rework SDO/SDI: U5.39 (SDO) <-> U4.11 (VID) "
            "e U5.40 (SDI) <-> U4.12 (VOC), sem curto entre os dois.");
        Serial.println(
            "[ATM90E36] DMA_CTRL (U5 pino 36) deve ficar em 0 V "
            "(jumper J9.2 -> J9.11/N).");
        Serial.println("[ATM90E36] Confira tambem +3V3PWR no TP14 (3,3 V em relacao a N).");
        g_meterReady = false;
        return;
    }

    printProbe(info.probe);
    printInit(info);

    g_meterReady = info.resetDone && info.configDone;
    g_lastMeasureMs = millis();
}

// --- Teste de estresse do barramento SPI ------------------------------------

constexpr sm::Atm90e36::StressReg kStressRegs[] = {
    {atm90e36::kRegMMode0, atm90e36::kMMode0Grid60Hz},
    {atm90e36::kRegMMode1, atm90e36::kDefaultMMode1},
    {atm90e36::kRegPlConstH, atm90e36::kDefaultPlConstH},
    {atm90e36::kRegPlConstL, atm90e36::kDefaultPlConstL},
    {atm90e36::kRegUgainA, atm90e36::kDefaultUgainA},
    {atm90e36::kRegIgainA, atm90e36::kDefaultIgainA},
};

constexpr size_t kStressRegCount = sizeof(kStressRegs) / sizeof(kStressRegs[0]);

struct StressConfig
{
    uint32_t clockHz;
    uint8_t mode;
    uint32_t iterations;
};

constexpr StressConfig kStressSweep[] = {
    {1000000, SPI_MODE0, 1000},  // ponto de operacao atual
    {1000000, SPI_MODE3, 1000},
    {500000, SPI_MODE0, 1000},
    {500000, SPI_MODE3, 1000},
    {250000, SPI_MODE0, 1000},
    {125000, SPI_MODE0, 500},
    {100000, SPI_MODE0, 500},
};

constexpr size_t kStressSweepCount = sizeof(kStressSweep) / sizeof(kStressSweep[0]);

void printStress(const sm::Atm90e36::StressResult& r)
{
    const uint32_t reads = r.reads == 0 ? 1 : r.reads;
    const double ppm =
        (1000000.0 * static_cast<double>(r.mismatches)) / static_cast<double>(reads);

    Serial.printf(
        " %4lu kHz modo %u: %6lu leituras | %6lu erros (%8.2f ppm) | "
        "consec=%lu | tx=%lu..%lu us",
        static_cast<unsigned long>(r.clockHz / 1000),
        static_cast<unsigned>(r.mode),
        static_cast<unsigned long>(r.reads),
        static_cast<unsigned long>(r.mismatches), ppm,
        static_cast<unsigned long>(r.maxConsecutive),
        static_cast<unsigned long>(r.txMinUs),
        static_cast<unsigned long>(r.txMaxUs));

    if (r.anyBad)
    {
        Serial.printf(" | 1o erro [0x%02X] esp=0x%04X lido=0x%04X",
                      static_cast<unsigned>(r.badAddress),
                      static_cast<unsigned>(r.badExpected),
                      static_cast<unsigned>(r.badActual));
    }

    Serial.print("\r\n");
}

void runStressSweep()
{
    if (!g_meterReady)
    {
        Serial.println("[STRESS] chip nao esta pronto; aguarde a inicializacao.");
        return;
    }

    Serial.printf("\r\n[STRESS] varredura: %lu configuracoes x %lu registradores\r\n",
                  static_cast<unsigned long>(kStressSweepCount),
                  static_cast<unsigned long>(kStressRegCount));

    for (size_t i = 0; i < kStressSweepCount; ++i)
    {
        const StressConfig& cfg = kStressSweep[i];
        const sm::Atm90e36::StressResult r = g_meter.stressSpi(
            kStressRegs, kStressRegCount, cfg.clockHz, cfg.mode, cfg.iterations);
        printStress(r);
        yield();
    }

    Serial.println("[STRESS] fim da varredura");
}

void runStressLong()
{
    if (!g_meterReady)
    {
        Serial.println("[STRESS] chip nao esta pronto; aguarde a inicializacao.");
        return;
    }

    constexpr uint32_t kChunkIterations = 2000;
    constexpr uint32_t kChunks = 30;  // ~15 s a 1 MHz

    Serial.printf(
        "\r\n[STRESS] longo: 1 MHz modo 0, %lu iteracoes x %lu chunks\r\n",
        static_cast<unsigned long>(kChunkIterations),
        static_cast<unsigned long>(kChunks));

    sm::Atm90e36::StressResult total;
    total.clockHz = 1000000;
    total.mode = SPI_MODE0;

    for (uint32_t c = 0; c < kChunks; ++c)
    {
        const sm::Atm90e36::StressResult r =
            g_meter.stressSpi(kStressRegs, kStressRegCount, 1000000, SPI_MODE0,
                              kChunkIterations);

        total.iterations += r.iterations;
        total.reads += r.reads;
        total.mismatches += r.mismatches;

        if (r.maxConsecutive > total.maxConsecutive)
            total.maxConsecutive = r.maxConsecutive;
        if (r.txMinUs < total.txMinUs)
            total.txMinUs = r.txMinUs;
        if (r.txMaxUs > total.txMaxUs)
            total.txMaxUs = r.txMaxUs;

        if (!total.anyBad && r.anyBad)
        {
            total.anyBad = true;
            total.badAddress = r.badAddress;
            total.badExpected = r.badExpected;
            total.badActual = r.badActual;
        }

        Serial.print('.');
        if ((c + 1) % 10 == 0)
            Serial.print("\r\n");
        yield();
    }

    Serial.print("\r\n");
    printStress(total);
    Serial.println("[STRESS] fim do teste longo");
}

void printCommands()
{
    Serial.println(
        "[CMD] t = varredura de estresse | l = teste longo 1 MHz | h = ajuda");
}

}  // namespace

void setup()
{
    // LEDs apagados; serao usados para indicar as fases em uma proxima etapa.
    const uint8_t leds[] = {board::kLedWifi, board::kLedL1, board::kLedL2,
                            board::kLedL3};
    for (const uint8_t pin : leds)
    {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }

    Serial.begin(115200);
    delay(300);  // aguarda o terminal/conversor USB-TTL estabilizar

    printBanner();

    g_meter.begin();
    startMeter();
    printCommands();
}

void loop()
{
    if (Serial.available() > 0)
    {
        const int command = Serial.read();

        if (command == 't' || command == 'T')
        {
            runStressSweep();
            g_lastMeasureMs = millis();
            return;
        }

        if (command == 'l' || command == 'L')
        {
            runStressLong();
            g_lastMeasureMs = millis();
            return;
        }

        if (command == 'h' || command == 'H' || command == '?')
        {
            printCommands();
            return;
        }
    }

    const uint32_t now = millis();

    if (!g_meterReady)
    {
        if (now - g_lastRetryMs >= kRetryIntervalMs)
        {
            g_lastRetryMs = now;
            startMeter();
        }
        return;
    }

    if (now - g_lastMeasureMs < kMeasureIntervalMs)
        return;

    g_lastMeasureMs = now;

    const sm::Atm90e36::Measurements measurements = g_meter.readMeasurements();

    if (!measurements.readOk)
    {
        Serial.println("[ATM90E36] ERRO: leituras invalidas. Reinicializando...");
        g_meterReady = false;
        g_lastRetryMs = now;
        return;
    }

    printMeasurements(measurements, now);
}
