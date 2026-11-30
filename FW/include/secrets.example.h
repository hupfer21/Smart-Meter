#pragma once

// =============================================================================
// Credenciais locais - copie este arquivo para include/secrets.h e preencha.
//
//   Copy-Item include\secrets.example.h include\secrets.h
//
// include/secrets.h esta no .gitignore e nao deve ser versionado.
// =============================================================================

// --- Wi-Fi (2,4 GHz; o ESP32-S3 nao acessa redes de 5 GHz) -------------------
#define SM_WIFI_SSID "NOME_DA_REDE"
#define SM_WIFI_PASSWORD "SENHA_DA_REDE"

// --- ThingsBoard -------------------------------------------------------------
// ThingsBoard Cloud: thingsboard.cloud:1883 (sem TLS) ou :8883 (TLS).
// Servidor local: IP da maquina, ex.: 192.168.0.10:1883.
#define SM_TB_HOST "thingsboard.cloud"
#define SM_TB_PORT 1883

// Devices -> seu dispositivo -> Access token.
#define SM_TB_TOKEN "COLE_O_ACCESS_TOKEN_AQUI"

// 1 = usa WiFiClientSecure (normalmente com a porta 8883).
// Sem SM_TB_CA_CERT o firmware usa setInsecure(), que NAO valida o certificado.
// Use apenas em testes de bancada.
#define SM_TB_USE_TLS 0

// Opcional: certificado CA em PEM para validar o servidor com TLS.
// Remova o comentario de bloco abaixo e cole o certificado.
/*
#define SM_TB_CA_CERT R"EOF(
-----BEGIN CERTIFICATE-----
COLE_AQUI_O_CERTIFICADO_CA
-----END CERTIFICATE-----
)EOF"
*/
