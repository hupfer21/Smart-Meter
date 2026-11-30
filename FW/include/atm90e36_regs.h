#pragma once

#include <cstdint>

/**
 * Mapa de registradores do ATM90E36 (M90E36A).
 *
 * Fonte: datasheet Atmel-46004B-SE-M90E36A (secao 6.1 - Register List) e
 * application note Atmel-46104A-SE-M90E36A.
 *
 * O protocolo SPI usa um cabecalho de 16 bits:
 *   bit 15     : 1 = leitura, 0 = escrita
 *   bits 14..10: don't care
 *   bits  9..0 : endereco do registrador
 * seguido de 16 bits de dado, tudo MSB-first. Modo SPI 0.
 */
namespace atm90e36
{

// --- Status e registradores especiais (0x00..0x1D) ---------------------------
constexpr uint16_t kRegSoftReset = 0x00;
constexpr uint16_t kRegSysStatus0 = 0x01;
constexpr uint16_t kRegSysStatus1 = 0x02;
constexpr uint16_t kRegFuncEn0 = 0x03;
constexpr uint16_t kRegFuncEn1 = 0x04;
constexpr uint16_t kRegZXConfig = 0x07;
constexpr uint16_t kRegSagTh = 0x08;
constexpr uint16_t kRegPhaseLossTh = 0x09;
constexpr uint16_t kRegINWarnTh0 = 0x0A;
constexpr uint16_t kRegINWarnTh1 = 0x0B;
constexpr uint16_t kRegTHDNUTh = 0x0C;
constexpr uint16_t kRegTHDNITh = 0x0D;
constexpr uint16_t kRegDMACtrl = 0x0E;
constexpr uint16_t kRegLastSpiData = 0x0F;

// --- Configuracao (0x30..0x3B) -----------------------------------------------
constexpr uint16_t kRegConfigStart = 0x30;
constexpr uint16_t kRegPlConstH = 0x31;
constexpr uint16_t kRegPlConstL = 0x32;
constexpr uint16_t kRegMMode0 = 0x33;
constexpr uint16_t kRegMMode1 = 0x34;
constexpr uint16_t kRegPStartTh = 0x35;
constexpr uint16_t kRegQStartTh = 0x36;
constexpr uint16_t kRegSStartTh = 0x37;
constexpr uint16_t kRegPPhaseTh = 0x38;
constexpr uint16_t kRegQPhaseTh = 0x39;
constexpr uint16_t kRegSPhaseTh = 0x3A;
constexpr uint16_t kRegCS0 = 0x3B;

// --- Calibracao de energia (0x40..0x4D) ---------------------------------------
constexpr uint16_t kRegCalStart = 0x40;
constexpr uint16_t kRegPOffsetA = 0x41;
constexpr uint16_t kRegQOffsetA = 0x42;
constexpr uint16_t kRegPOffsetB = 0x43;
constexpr uint16_t kRegQOffsetB = 0x44;
constexpr uint16_t kRegPOffsetC = 0x45;
constexpr uint16_t kRegQOffsetC = 0x46;
constexpr uint16_t kRegGainA = 0x47;
constexpr uint16_t kRegPhiA = 0x48;
constexpr uint16_t kRegGainB = 0x49;
constexpr uint16_t kRegPhiB = 0x4A;
constexpr uint16_t kRegGainC = 0x4B;
constexpr uint16_t kRegPhiC = 0x4C;
constexpr uint16_t kRegCS1 = 0x4D;

// --- Calibracao fundamental/harmonica (0x50..0x57) ----------------------------
constexpr uint16_t kRegHarmStart = 0x50;
constexpr uint16_t kRegPOffsetAF = 0x51;
constexpr uint16_t kRegPOffsetBF = 0x52;
constexpr uint16_t kRegPOffsetCF = 0x53;
constexpr uint16_t kRegPGainAF = 0x54;
constexpr uint16_t kRegPGainBF = 0x55;
constexpr uint16_t kRegPGainCF = 0x56;
constexpr uint16_t kRegCS2 = 0x57;

// --- Calibracao de medicao (0x60..0x6F) ---------------------------------------
constexpr uint16_t kRegAdjStart = 0x60;
constexpr uint16_t kRegUgainA = 0x61;
constexpr uint16_t kRegIgainA = 0x62;
constexpr uint16_t kRegUoffsetA = 0x63;
constexpr uint16_t kRegIoffsetA = 0x64;
constexpr uint16_t kRegUgainB = 0x65;
constexpr uint16_t kRegIgainB = 0x66;
constexpr uint16_t kRegUoffsetB = 0x67;
constexpr uint16_t kRegIoffsetB = 0x68;
constexpr uint16_t kRegUgainC = 0x69;
constexpr uint16_t kRegIgainC = 0x6A;
constexpr uint16_t kRegUoffsetC = 0x6B;
constexpr uint16_t kRegIoffsetC = 0x6C;
constexpr uint16_t kRegIgainN = 0x6D;
constexpr uint16_t kRegIoffsetN = 0x6E;
constexpr uint16_t kRegCS3 = 0x6F;

// --- Energia (0x80..0x99) -----------------------------------------------------
constexpr uint16_t kRegAPenergyT = 0x80;
constexpr uint16_t kRegAPenergyA = 0x81;
constexpr uint16_t kRegAPenergyB = 0x82;
constexpr uint16_t kRegAPenergyC = 0x83;
constexpr uint16_t kRegANenergyT = 0x84;
constexpr uint16_t kRegANenergyA = 0x85;
constexpr uint16_t kRegANenergyB = 0x86;
constexpr uint16_t kRegANenergyC = 0x87;
constexpr uint16_t kRegRPenergyT = 0x88;
constexpr uint16_t kRegRPenergyA = 0x89;
constexpr uint16_t kRegRPenergyB = 0x8A;
constexpr uint16_t kRegRPenergyC = 0x8B;
constexpr uint16_t kRegRNenergyT = 0x8C;
constexpr uint16_t kRegRNenergyA = 0x8D;
constexpr uint16_t kRegRNenergyB = 0x8E;
constexpr uint16_t kRegRNenergyC = 0x8F;
constexpr uint16_t kRegSAenergyT = 0x90;
constexpr uint16_t kRegSenergyA = 0x91;
constexpr uint16_t kRegSenergyB = 0x92;
constexpr uint16_t kRegSenergyC = 0x93;
constexpr uint16_t kRegSVenergyT = 0x94;
constexpr uint16_t kRegEnStatus0 = 0x95;
constexpr uint16_t kRegEnStatus1 = 0x96;
constexpr uint16_t kRegSVmeanT = 0x98;
constexpr uint16_t kRegSVmeanTLSB = 0x99;

// --- Potencia e fator de potencia (0xB0..0xCB) --------------------------------
constexpr uint16_t kRegPmeanT = 0xB0;
constexpr uint16_t kRegPmeanA = 0xB1;
constexpr uint16_t kRegPmeanB = 0xB2;
constexpr uint16_t kRegPmeanC = 0xB3;
constexpr uint16_t kRegQmeanT = 0xB4;
constexpr uint16_t kRegQmeanA = 0xB5;
constexpr uint16_t kRegQmeanB = 0xB6;
constexpr uint16_t kRegQmeanC = 0xB7;
constexpr uint16_t kRegSAmeanT = 0xB8;
constexpr uint16_t kRegSmeanA = 0xB9;
constexpr uint16_t kRegSmeanB = 0xBA;
constexpr uint16_t kRegSmeanC = 0xBB;
constexpr uint16_t kRegPFmeanT = 0xBC;
constexpr uint16_t kRegPFmeanA = 0xBD;
constexpr uint16_t kRegPFmeanB = 0xBE;
constexpr uint16_t kRegPFmeanC = 0xBF;
constexpr uint16_t kRegPmeanTLSB = 0xC0;
constexpr uint16_t kRegPmeanALSB = 0xC1;
constexpr uint16_t kRegPmeanBLSB = 0xC2;
constexpr uint16_t kRegPmeanCLSB = 0xC3;
constexpr uint16_t kRegQmeanTLSB = 0xC4;
constexpr uint16_t kRegQmeanALSB = 0xC5;
constexpr uint16_t kRegQmeanBLSB = 0xC6;
constexpr uint16_t kRegQmeanCLSB = 0xC7;
constexpr uint16_t kRegSAmeanTLSB = 0xC8;
constexpr uint16_t kRegSmeanALSB = 0xC9;
constexpr uint16_t kRegSmeanBLSB = 0xCA;
constexpr uint16_t kRegSmeanCLSB = 0xCB;

// --- RMS e potencias fundamental/harmonica (0xD0..0xEF) -----------------------
constexpr uint16_t kRegPmeanTF = 0xD0;
constexpr uint16_t kRegPmeanAF = 0xD1;
constexpr uint16_t kRegPmeanBF = 0xD2;
constexpr uint16_t kRegPmeanCF = 0xD3;
constexpr uint16_t kRegPmeanTH = 0xD4;
constexpr uint16_t kRegPmeanAH = 0xD5;
constexpr uint16_t kRegPmeanBH = 0xD6;
constexpr uint16_t kRegPmeanCH = 0xD7;
constexpr uint16_t kRegIrmsN1 = 0xD8;
constexpr uint16_t kRegUrmsA = 0xD9;
constexpr uint16_t kRegUrmsB = 0xDA;
constexpr uint16_t kRegUrmsC = 0xDB;
constexpr uint16_t kRegIrmsN0 = 0xDC;
constexpr uint16_t kRegIrmsA = 0xDD;
constexpr uint16_t kRegIrmsB = 0xDE;
constexpr uint16_t kRegIrmsC = 0xDF;

// --- THD+N, frequencia, angulo e temperatura (0xF1..0xFF) ---------------------
constexpr uint16_t kRegTHDNUA = 0xF1;
constexpr uint16_t kRegTHDNUB = 0xF2;
constexpr uint16_t kRegTHDNUC = 0xF3;
constexpr uint16_t kRegTHDNIA = 0xF5;
constexpr uint16_t kRegTHDNIB = 0xF6;
constexpr uint16_t kRegTHDNIC = 0xF7;
constexpr uint16_t kRegFreq = 0xF8;
constexpr uint16_t kRegPAngleA = 0xF9;
constexpr uint16_t kRegPAngleB = 0xFA;
constexpr uint16_t kRegPAngleC = 0xFB;
constexpr uint16_t kRegTemp = 0xFC;
constexpr uint16_t kRegUAngleA = 0xFD;
constexpr uint16_t kRegUAngleB = 0xFE;
constexpr uint16_t kRegUAngleC = 0xFF;

// --- Valores magicos ----------------------------------------------------------
constexpr uint16_t kSoftResetMagic = 0x789A;

/// Valores do registrador de start (ConfigStart/CalStart/HarmStart/AdjStart).
constexpr uint16_t kStartPowerOn = 0x6886;       // estado apos reset
constexpr uint16_t kStartCalibration = 0x5678;   // permite programar, sem checksum
constexpr uint16_t kStartOperation = 0x8765;     // habilita medicao + checksum

// --- Valores padrao de fabrica (usados no probe) ------------------------------
constexpr uint16_t kDefaultMMode0 = 0x0087;     // 3P4W, 50 Hz
constexpr uint16_t kDefaultMMode1 = 0x0000;     // PGA 1x
constexpr uint16_t kDefaultPlConstH = 0x0861;
constexpr uint16_t kDefaultPlConstL = 0xC468;
constexpr uint16_t kDefaultUgainA = 0xCE40;
constexpr uint16_t kDefaultIgainA = 0x7530;
constexpr uint16_t kDefaultCS0 = 0x421C;

// --- Bits de SysStatus0 (leitura limpa o registrador) -------------------------
constexpr uint16_t kSysStatus0Cs0Err = 0x4000;
constexpr uint16_t kSysStatus0Cs1Err = 0x1000;
constexpr uint16_t kSysStatus0Cs2Err = 0x0400;
constexpr uint16_t kSysStatus0Cs3Err = 0x0100;
constexpr uint16_t kSysStatus0URevWn = 0x0080;
constexpr uint16_t kSysStatus0IRevWn = 0x0040;
constexpr uint16_t kSysStatus0SagWarn = 0x0008;
constexpr uint16_t kSysStatus0PhaseLoseWn = 0x0004;

// --- Bits de SysStatus1 (leitura limpa o registrador) -------------------------
constexpr uint16_t kSysStatus1INOv1 = 0x8000;
constexpr uint16_t kSysStatus1INOv0 = 0x4000;
constexpr uint16_t kSysStatus1THDUOv = 0x0800;
constexpr uint16_t kSysStatus1THDIOv = 0x0400;
constexpr uint16_t kSysStatus1DFTDone = 0x0200;
constexpr uint16_t kSysStatus1RevQchgT = 0x0080;
constexpr uint16_t kSysStatus1RevPchgT = 0x0008;

// --- Bits de MMode0 -----------------------------------------------------------
constexpr uint16_t kMMode0I1I3Swap = 0x2000;
constexpr uint16_t kMMode0Freq60Hz = 0x1000;
constexpr uint16_t kMMode0HPFOff = 0x0800;
constexpr uint16_t kMMode03P3W = 0x0100;
constexpr uint16_t kMMode0001LSB = 0x0200;

/// MMode0 configurado para rede de 60 Hz (3P4W), mantendo o resto no padrao.
/// O valor de fabrica (0x0087, 50 Hz) continua sendo usado no probe.
constexpr uint16_t kMMode0Grid60Hz = kDefaultMMode0 | kMMode0Freq60Hz;

// --- Bits de EnStatus0 --------------------------------------------------------
constexpr uint16_t kEnStatus0TQNoload = 0x8000;
constexpr uint16_t kEnStatus0TPNoload = 0x4000;

// --- Configuracao SPI ---------------------------------------------------------
/// 1 MHz atende tCLH(min) = 5T+10ns com folga no modo 0 (50% de duty).
constexpr uint32_t kSpiClockHz = 1000000;
constexpr uint32_t kSpiClockFallbackHz[] = {500000, 250000, 125000, 100000};

}  // namespace atm90e36
