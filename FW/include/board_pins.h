#pragma once

#include <cstdint>

/**
 * Mapeamento de pinos da placa Smart Meter (ESP32-S3-WROOM-1).
 *
 * Os nomes de rede foram extraidos do esquematico/PCB (KiCad) do projeto.
 * Pinos ainda nao usados pelo firmware ficam documentados aqui para as
 * proximas etapas (Wi-Fi/ThingsBoard, OLED, botoes...).
 */
namespace board
{

// --- LEDs de status (ativos em nivel alto) -----------------------------------
constexpr uint8_t kLedWifi = 6;     // IO6  -> LED_WIFI (D4)
constexpr uint8_t kLedL1 = 7;       // IO7  -> LED_L1 (D1)
constexpr uint8_t kLedL2 = 15;      // IO15 -> LED_L2 (D2)
constexpr uint8_t kLedL3 = 16;      // IO16 -> LED_L3 (D3)

// --- ATM90E36 (SPI) ----------------------------------------------------------
constexpr uint8_t kSpiSclk = 12;    // IO12 -> MCU_SCLK
constexpr uint8_t kSpiMiso = 10;    // IO10 -> MCU_MISO
constexpr uint8_t kSpiMosi = 11;    // IO11 -> MCU_MOSI
constexpr uint8_t kSpiCs = 13;      // IO13 -> MCU_CS

// --- ATM90E36 (modo de potencia) ---------------------------------------------
// PM1:PM0 = 11 -> modo normal; 00 -> idle.
// O circuito usa optoacoplador PC817: GPIO baixo liga o opto e puxa PMx
// para baixo; GPIO alto mantem PMx em nivel alto (normal).
constexpr uint8_t kPm0 = 45;        // IO45 -> PMC_0
constexpr uint8_t kPm1 = 48;        // IO48 -> PMC_1

// --- OLED (I2C) ---------------------------------------------------------------
constexpr uint8_t kI2cSda = 40;     // IO40 -> SDA
constexpr uint8_t kI2cScl = 41;     // IO41 -> SCL

}  // namespace board
