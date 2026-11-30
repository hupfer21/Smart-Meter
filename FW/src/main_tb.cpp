/**
 * Smart Meter - firmware ESP32-S3 + ThingsBoard
 *
 * Versao de producao/telemetria:
 *   - le o ATM90E36 via SPI a cada 1 s (mesmo driver da versao de diagnostico);
 *   - mantem Wi-Fi com reconexao automatica;
 *   - publica telemetria e atributos no ThingsBoard via MQTT;
 *   - aceita RPC (intervalo, limiar de fase, status, reset de energia, reboot);
 *   - acumula energia (kWh/kvarh) a partir de P/Q e persiste na NVS;
 *   - usa os LEDs L1/L2/L3 para indicar fases energizadas e o LED_WIFI para
 *     indicar o estado da conexao.
 *
 * Credenciais: include/secrets.h (copie de secrets.example.h).
 * Build: pio run -e smart-meter-tb -t upload
 */

#include <Arduino.h>
#include <esp_mac.h>

#include "app_config.h"
#include "atm90e36.h"
#include "board_pins.h"
#include "tb/device_settings.h"
#include "tb/energy_accumulator.h"
#include "tb/telemetry.h"
#include "tb/thingsboard_client.h"

namespace
{

constexpr sm::Atm90e36::Pins kMeterPins{
    board::kSpiSclk, board::kSpiMiso, board::kSpiMosi,
    board::kSpiCs,   board::kPm0,     board::kPm1,
};

sm::Atm90e36 g_meter(kMeterPins);
sm::DeviceSettings g_settings;
sm::EnergyAccumulator g_energy;
sm::ThingsBoardClient g_tb(g_settings, g_energy);

bool g_meterReady = false;
bool g_hasTelemetry = false;
bool g_forcePublish = false;
bool g_wasMqttConnected = false;

uint32_t g_lastMeasureMs = 0;
uint32_t g_lastRetryMs = 0;
uint32_t g_lastPublishMs = 0;
uint32_t g_lastSerialMs = 0;
uint32_t g_sample = 0;

sm::Telemetry g_lastTelemetry;

void setPhaseLeds(bool a, bool b, bool c)
{
    digitalWrite(board::kLedL1, a ? HIGH : LOW);
    digitalWrite(board::kLedL2, b ? HIGH : LOW);
    digitalWrite(board::kLedL3, c ? HIGH : LOW);
}

void printBanner()
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    Serial.println();
    Serial.println("==============================================");
    Serial.println(" Smart Meter - ESP32-S3 + ThingsBoard");
    Serial.println("==============================================");
    Serial.printf(" Firmware....: %s\r\n", app::kFirmwareVersion);
    Serial.printf(" Chip........: %s rev %u\r\n", ESP.getChipModel(),
                  static_cast<unsigned>(ESP.getChipRevision()));
    Serial.printf(" Cores.......: %u @ %u MHz\r\n",
                  static_cast<unsigned>(ESP.getChipCores()),
                  static_cast<unsigned>(getCpuFrequencyMhz()));
    Serial.printf(" Flash.......: %u MB\r\n",
                  static_cast<unsigned>(ESP.getFlashChipSize() /
                                        (1024U * 1024U)));
    Serial.printf(" MAC.........: %02X:%02X:%02X:%02X:%02X:%02X\r\n", mac[0],
                  mac[1], mac[2], mac[3], mac[4], mac[5]);
    Serial.printf(" Wi-Fi.......: %s\r\n", SM_WIFI_SSID);
    Serial.printf(" ThingsBoard.: %s:%u\r\n", SM_TB_HOST,
                  static_cast<unsigned>(SM_TB_PORT));
    Serial.println("----------------------------------------------");
}

void printHelp()
{
    Serial.println(
        "[CMD] h=ajuda | s=status | p=publicar agora | w=reconectar | "
        "e=energia | x=zerar energia");
}

void printStatus()
{
    Serial.println("\r\n--- status ---");
    Serial.printf(" Firmware....: %s\r\n", app::kFirmwareVersion);
    Serial.printf(" Wi-Fi.......: %s | IP %s | RSSI %d dBm\r\n",
                  g_tb.wifiConnected() ? "conectado" : "desconectado",
                  g_tb.ipAddress(), g_tb.rssi());
    Serial.printf(" MQTT........: %s | publicacoes %lu\r\n",
                  g_tb.mqttConnected() ? "conectado" : "desconectado",
                  static_cast<unsigned long>(g_tb.publishCount()));
    Serial.printf(" Medidor.....: %s\r\n", g_meterReady ? "OK" : "FALHA");
    if (g_hasTelemetry)
    {
        Serial.printf(" Ultima......: P=%.0f W | U=%.1f/%.1f/%.1f V | "
                      "amostra %lu\r\n",
                      static_cast<double>(g_lastTelemetry.activePowerTotal),
                      static_cast<double>(g_lastTelemetry.voltage[0]),
                      static_cast<double>(g_lastTelemetry.voltage[1]),
                      static_cast<double>(g_lastTelemetry.voltage[2]),
                      static_cast<unsigned long>(g_lastTelemetry.sample));
    }
    Serial.printf(" Intervalo...: %lu s | limiar de fase %.1f V\r\n",
                  static_cast<unsigned long>(g_settings.telemetryIntervalS()),
                  static_cast<double>(g_settings.phaseThresholdV()));
    Serial.printf(" Energia.....: import %.3f kWh | export %.3f kWh\r\n",
                  g_energy.importKwh(), g_energy.exportKwh());
    Serial.printf(" Reativo.....: import %.3f kvarh | export %.3f kvarh\r\n",
                  g_energy.reactiveImportKvarh(),
                  g_energy.reactiveExportKvarh());
    Serial.printf(" Heap........: %lu bytes | uptime %lu s\r\n",
                  static_cast<unsigned long>(ESP.getFreeHeap()),
                  static_cast<unsigned long>(millis() / 1000));
}

void printEnergy()
{
    Serial.printf(
        "[ENERGY] import %.3f kWh | export %.3f kWh | "
        "reativo import %.3f kvarh | export %.3f kvarh\r\n",
        g_energy.importKwh(), g_energy.exportKwh(),
        g_energy.reactiveImportKvarh(), g_energy.reactiveExportKvarh());
}

void printMeasurementLine(const sm::Telemetry& t)
{
    Serial.printf(
        "[MEAS] U=%.1f/%.1f/%.1f V | I=%.3f/%.3f/%.3f A | P=%.0f W | "
        "Q=%.0f var | PF=%.3f | F=%.2f Hz | T=%.0f C | E=%.3f kWh | "
        "WiFi=%s MQTT=%s",
        static_cast<double>(t.voltage[0]), static_cast<double>(t.voltage[1]),
        static_cast<double>(t.voltage[2]), static_cast<double>(t.current[0]),
        static_cast<double>(t.current[1]), static_cast<double>(t.current[2]),
        static_cast<double>(t.activePowerTotal),
        static_cast<double>(t.reactivePowerTotal),
        static_cast<double>(t.powerFactorTotal),
        static_cast<double>(t.frequency), static_cast<double>(t.temperature),
        static_cast<double>(t.energyImportKwh),
        g_tb.wifiConnected() ? "ok" : "--",
        g_tb.mqttConnected() ? "ok" : "--");

    if (t.phaseLoss)
        Serial.print(" | PHASE_LOSS");
    if (t.voltageSag)
        Serial.print(" | SAG");

    Serial.print("\r\n");
}

void startMeter()
{
    Serial.println("[ATM90E36] Inicializando...");

    sm::Atm90e36::Config config;
    config.mmode0 = atm90e36::kMMode0Grid60Hz;

    const sm::Atm90e36::InitInfo info = g_meter.init(config);

    if (!info.probe.ok)
    {
        Serial.println(
            "[ATM90E36] ERRO: chip nao respondeu ao probe SPI. "
            "Nova tentativa em 5 s.");
        g_meterReady = false;
        setPhaseLeds(false, false, false);
        return;
    }

    Serial.printf("[ATM90E36] SPI %lu Hz modo %u | CS0 %s | MMode0=0x%04X\r\n",
                  static_cast<unsigned long>(info.probe.clockHz),
                  static_cast<unsigned>(info.probe.spiMode),
                  info.checksumOk
                      ? "OK"
                      : (info.checksumFallback ? "fallback 0x5678" : "ERRO"),
                  info.mmode0Readback);

    g_meterReady = info.resetDone && info.configDone;

    if (g_meterReady)
    {
        g_energy.resetTiming();
        g_lastMeasureMs = millis();
        Serial.println("[ATM90E36] Medicao ativa (rede 60 Hz).");
    }
    else
    {
        Serial.println(
            "[ATM90E36] ERRO na inicializacao. Nova tentativa em 5 s.");
        setPhaseLeds(false, false, false);
    }
}

sm::Telemetry makeTelemetry(const sm::Atm90e36::Measurements& m)
{
    sm::Telemetry t;

    for (int i = 0; i < 3; ++i)
    {
        t.voltage[i] = static_cast<float>(m.urms[i]) / 100.0f;
        t.current[i] = static_cast<float>(m.irms[i]) / 1000.0f;
        t.activePower[i] = static_cast<float>(m.pmean[i]);
        t.reactivePower[i] = static_cast<float>(m.qmean[i]);
        t.apparentPower[i] = static_cast<float>(m.smean[i]);
        t.powerFactor[i] = static_cast<float>(m.pf[i]) / 1000.0f;
        t.thdVoltage[i] = static_cast<float>(m.thdU[i]) / 100.0f;
        t.thdCurrent[i] = static_cast<float>(m.thdI[i]) / 100.0f;
        t.phaseOn[i] = t.voltage[i] >= g_settings.phaseThresholdV();
    }

    t.currentNeutral = static_cast<float>(m.irmsN0) / 1000.0f;

    t.activePowerTotal = static_cast<float>(m.pmeanTotal) * 4.0f;
    t.reactivePowerTotal = static_cast<float>(m.qmeanTotal) * 4.0f;
    t.apparentPowerTotal = static_cast<float>(m.smeanTotal) * 4.0f;
    t.powerFactorTotal = static_cast<float>(m.pfTotal) / 1000.0f;

    t.frequency = static_cast<float>(m.frequency) / 100.0f;
    t.temperature = static_cast<float>(m.temperature);

    t.energyImportKwh = static_cast<float>(g_energy.importKwh());
    t.energyExportKwh = static_cast<float>(g_energy.exportKwh());
    t.energyReactiveImportKvarh =
        static_cast<float>(g_energy.reactiveImportKvarh());
    t.energyReactiveExportKvarh =
        static_cast<float>(g_energy.reactiveExportKvarh());

    t.voltageSag = (m.sysStatus0 & atm90e36::kSysStatus0SagWarn) != 0;
    t.phaseLoss = (m.sysStatus0 & atm90e36::kSysStatus0PhaseLoseWn) != 0;
    t.meterOk = true;

    t.sample = ++g_sample;
    t.uptimeS = millis() / 1000;
    t.freeHeap = ESP.getFreeHeap();
    t.rssi = g_tb.rssi();

    t.sysStatus0 = m.sysStatus0;
    t.sysStatus1 = m.sysStatus1;
    t.enStatus0 = m.enStatus0;
    t.enStatus1 = m.enStatus1;

    return t;
}

void updateWifiLed(uint32_t now)
{
    if (g_tb.mqttConnected())
    {
        digitalWrite(board::kLedWifi, HIGH);
        return;
    }

    if (g_tb.wifiConnected())
    {
        // Wi-Fi ok, MQTT ainda nao: pisca 200 ms a cada 1 s.
        digitalWrite(board::kLedWifi, (now % 1000) < 200 ? HIGH : LOW);
        return;
    }

    // Sem Wi-Fi: pulso curto a cada 2 s.
    digitalWrite(board::kLedWifi, (now % 2000) < 50 ? HIGH : LOW);
}

void handleSerial()
{
    while (Serial.available() > 0)
    {
        const int command = Serial.read();

        switch (command)
        {
            case 'h':
            case 'H':
            case '?':
                printHelp();
                break;

            case 's':
            case 'S':
                printStatus();
                break;

            case 'p':
            case 'P':
                g_forcePublish = true;
                Serial.println("[CMD] Publicacao forcada no proximo ciclo");
                break;

            case 'w':
            case 'W':
                g_tb.requestReconnect();
                break;

            case 'e':
            case 'E':
                printEnergy();
                break;

            case 'x':
            case 'X':
                g_energy.reset();
                break;

            default:
                break;
        }
    }
}

}  // namespace

void setup()
{
    const uint8_t leds[] = {board::kLedWifi, board::kLedL1, board::kLedL2,
                            board::kLedL3};
    for (const uint8_t pin : leds)
    {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }

    Serial.begin(115200);
    delay(300);

    printBanner();

    g_settings.begin();
    g_energy.begin();

    g_meter.begin();
    startMeter();

    sm::ThingsBoardClient::Options options;
    options.ssid = SM_WIFI_SSID;
    options.password = SM_WIFI_PASSWORD;
    options.host = SM_TB_HOST;
    options.port = static_cast<uint16_t>(SM_TB_PORT);
    options.token = SM_TB_TOKEN;
    options.fwVersion = app::kFirmwareVersion;
    options.deviceName = "Smart Meter";

    g_tb.begin(options);
    printHelp();
}

void loop()
{
    const uint32_t now = millis();

    handleSerial();
    g_tb.update();
    g_energy.task(now);
    updateWifiLed(now);

    const bool mqttNow = g_tb.mqttConnected();
    if (mqttNow && !g_wasMqttConnected)
        g_forcePublish = true;
    g_wasMqttConnected = mqttNow;

    const uint32_t intervalMs = g_settings.telemetryIntervalS() * 1000UL;

    if (!g_meterReady)
    {
        if (now - g_lastRetryMs >= app::kMeterRetryIntervalMs)
        {
            g_lastRetryMs = now;
            startMeter();
        }

        if (g_forcePublish || now - g_lastPublishMs >= intervalMs)
        {
            g_forcePublish = false;
            g_lastPublishMs = now;
            g_tb.publishHeartbeat(false, now / 1000, g_tb.rssi(),
                                  ESP.getFreeHeap());
        }

        return;
    }

    if (now - g_lastMeasureMs < app::kMeasureIntervalMs)
        return;

    g_lastMeasureMs = now;

    const sm::Atm90e36::Measurements measurements = g_meter.readMeasurements();

    if (!measurements.readOk)
    {
        Serial.println(
            "[ATM90E36] ERRO: leituras invalidas. Reinicializando...");
        g_meterReady = false;
        g_lastRetryMs = now;
        setPhaseLeds(false, false, false);
        return;
    }

    g_energy.update(static_cast<float>(measurements.pmeanTotal) * 4.0f,
                    static_cast<float>(measurements.qmeanTotal) * 4.0f, now);

    const sm::Telemetry telemetry = makeTelemetry(measurements);
    g_lastTelemetry = telemetry;
    g_hasTelemetry = true;

    setPhaseLeds(telemetry.phaseOn[0], telemetry.phaseOn[1],
                 telemetry.phaseOn[2]);

    if (now - g_lastSerialMs >= app::kSerialStatusIntervalMs)
    {
        g_lastSerialMs = now;
        printMeasurementLine(telemetry);
    }

    if (g_forcePublish || now - g_lastPublishMs >= intervalMs)
    {
        g_forcePublish = false;
        g_lastPublishMs = now;
        g_tb.publishTelemetry(telemetry);
    }
}
