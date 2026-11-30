# Firmware - Smart Meter (ESP32-S3)

Firmware do medidor de energia trifasico baseado no ESP32-S3-WROOM-1 e no
ATM90E36, com duas variantes:

| Ambiente PlatformIO | Arquivo principal | Uso |
| ------------------- | ----------------- | --- |
| `smart-meter-tb` (**default**) | `src/main_tb.cpp` | Wi-Fi + ThingsBoard MQTT, telemetria, RPC e dashboards |
| `smart-meter` | `src/main.cpp` | Diagnostico do ATM90E36 pela UART (sem Wi-Fi) |

O driver SPI do ATM90E36 e o mapeamento de pinos sao compartilhados pelas duas
variantes. A versao de diagnostico continua disponivel para bancada.

## Estado atual

- Driver SPI do ATM90E36 validado no hardware (probe, soft reset, configuracao
  `0x31..0x3A`, checksum CS0, rede de 60 Hz).
- Leitura de tensao, corrente (fases e neutro), potencia ativa/reativa/aparente,
  fator de potencia, angulo, frequencia, temperatura e THD.
- Wi-Fi com reconexao automatica e LED de status.
- MQTT no ThingsBoard com telemetria, atributos, heartbeat e LWT (`online`).
- RPC: intervalo de telemetria, limiar de fase, status, reset de energia e
  reboot.
- Shared attributes: `telemetry_interval_s` e `phase_threshold_v`.
- Energia acumulada em kWh/kvarh, persistida na NVS.
- LEDs L1/L2/L3 indicam as fases acima do limiar configurado.

A calibracao (Ugain/Igain/offsets) ainda nao foi feita: os ganhos de fabrica
sao mantidos, portanto as medicoes e a energia sao **indicativas**, nao fiscais.

## Inicio rapido no ThingsBoard

### 1. Criar o dispositivo

No ThingsBoard (Cloud ou servidor local):

1. `Entities` -> `Devices` -> `+` -> `Add new device`.
2. Nome sugerido: `Smart Meter`.
3. Abra o dispositivo -> `Details` -> copie o **Access token**.

Nao e necessario criar telemetria/atributos manualmente: o ThingsBoard cria as
chaves quando o dispositivo publica.

### 2. Configurar Wi-Fi e token

```powershell
cd FW
Copy-Item include\secrets.example.h include\secrets.h
```

Edite `include/secrets.h`:

```c
#define SM_WIFI_SSID "NOME_DA_REDE"
#define SM_WIFI_PASSWORD "SENHA_DA_REDE"

#define SM_TB_HOST "thingsboard.cloud"   // ou IP do servidor local
#define SM_TB_PORT 1883
#define SM_TB_TOKEN "ACCESS_TOKEN_DO_DISPOSITIVO"

#define SM_TB_USE_TLS 0
```

`include/secrets.h` esta no `.gitignore` e nao deve ser versionado.

> O ESP32-S3 usa apenas Wi-Fi **2,4 GHz**. Redes de 5 GHz nao funcionam.

### 3. Compilar e gravar

```powershell
cd FW

# firmware ThingsBoard (ambiente default)
pio run -e smart-meter-tb
pio run -e smart-meter-tb -t upload

# monitor serial
pio device monitor
```

Se o `pio` nao estiver no PATH desta maquina:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e smart-meter-tb -t upload
```

### 4. Verificar

No monitor serial, o boot deve mostrar algo como:

```
[WiFi] Conectando a "SUA_REDE" (hostname smart-meter-xxxxxx)...
[WiFi] Conectado: IP 192.168.0.50 | RSSI -58 dBm
[TB] Conectando MQTT em thingsboard.cloud:1883...
[TB] MQTT conectado (IP 192.168.0.50, RSSI -58 dBm)
[ATM90E36] Medicao ativa (rede 60 Hz).
```

No ThingsBoard, abra o dispositivo em `Latest telemetry` e confira as chaves
`voltage_a`, `active_power_total`, `energy_import_kwh`, etc.

## Telemetria publicada

Topico MQTT: `v1/devices/me/telemetry` (o firmware cuida disso).

| Grupo | Chaves | Unidade |
| ----- | ------ | ------- |
| Tensao | `voltage_a`, `voltage_b`, `voltage_c` | V RMS |
| Corrente | `current_a`, `current_b`, `current_c`, `current_n` | A RMS |
| Potencia ativa | `active_power_a`, `active_power_b`, `active_power_c`, `active_power_total` | W |
| Potencia reativa | `reactive_power_a`, `reactive_power_b`, `reactive_power_c`, `reactive_power_total` | var |
| Potencia aparente | `apparent_power_a`, `apparent_power_b`, `apparent_power_c`, `apparent_power_total` | VA |
| Fator de potencia | `power_factor_a`, `power_factor_b`, `power_factor_c`, `power_factor_total` | -1..1 |
| Rede | `frequency` | Hz |
| Temperatura | `temperature` | C |
| THD | `thd_voltage_a/b/c`, `thd_current_a/b/c` | % |
| Energia | `energy_import_kwh`, `energy_export_kwh`, `energy_reactive_import_kvarh`, `energy_reactive_export_kvarh` | kWh / kvarh |
| Fases | `phase_a_on`, `phase_b_on`, `phase_c_on` | booleano |
| Alarmes | `voltage_sag`, `phase_loss` | booleano |
| Saude | `meter_ok`, `sample`, `uptime_s`, `wifi_rssi`, `free_heap` | - |
| Status do chip | `sys_status0`, `sys_status1`, `en_status0`, `en_status1` | registrador |

Exemplo de payload:

```json
{
  "voltage_a": 127.31,
  "voltage_b": 127.05,
  "voltage_c": 127.22,
  "current_a": 1.234,
  "current_b": 1.198,
  "current_c": 1.211,
  "current_n": 0.042,
  "active_power_a": 150,
  "active_power_b": 148,
  "active_power_c": 149,
  "active_power_total": 447,
  "reactive_power_total": 21,
  "apparent_power_total": 448,
  "power_factor_total": 0.998,
  "frequency": 60.01,
  "temperature": 31,
  "energy_import_kwh": 12.345,
  "phase_a_on": true,
  "phase_b_on": true,
  "phase_c_on": true,
  "voltage_sag": false,
  "phase_loss": false,
  "meter_ok": true,
  "sample": 1234,
  "uptime_s": 1234,
  "wifi_rssi": -58,
  "free_heap": 245000
}
```

### Atributos publicados

Topico: `v1/devices/me/attributes` (client-side attributes).

`fw_version`, `device_name`, `ip`, `mac`, `hostname`, `telemetry_interval_s`,
`phase_threshold_v`, `reset_reason`, `chip`, `flash_mb`.

O firmware tambem publica `online: true` ao conectar e usa LWT
`online: false` para queda nao graciosa.

## RPC

O dispositivo assina `v1/devices/me/rpc/request/+` e responde em
`v1/devices/me/rpc/response/<id>`.

No ThingsBoard, use `Devices` -> seu dispositivo -> `RPC debug terminal`.

| Metodo | Parametros | Efeito |
| ------ | ---------- | ------ |
| `setTelemetryInterval` | `10` ou `{"interval_s":10}` | Intervalo de publicacao (1..3600 s) |
| `setPhaseThreshold` | `30` ou `{"threshold_v":30}` | Limiar de fase dos LEDs (1..1000 V) |
| `getStatus` | - | Retorna IP, RSSI, heap, energia, ultima amostra |
| `resetEnergy` | - | Zera kWh/kvarh persistidos |
| `reboot` | - | Reinicia o ESP32 em ~1 s |

Exemplo de request no terminal de RPC:

```json
{"method":"setTelemetryInterval","params":10}
```

A resposta e um JSON, por exemplo:

```json
{"ok":true,"telemetry_interval_s":10}
```

## Shared attributes

Em `Devices` -> seu dispositivo -> `Attributes`, crie atributos **shared**:

| Atributo | Tipo | Padrao | Efeito |
| -------- | ---- | ------ | ------ |
| `telemetry_interval_s` | inteiro | 5 | Intervalo de publicacao |
| `phase_threshold_v` | double | 30 | Limiar dos LEDs de fase |

Quando o valor muda no ThingsBoard, o dispositivo aplica, salva na NVS e
republica os atributos client-side com o valor efetivo.

## Dashboards sugeridos

Crie um dashboard e um alias de entidade apontando para o dispositivo
`Smart Meter`. Widgets uteis:

- **Cards de valor atual**: `voltage_a/b/c`, `current_a/b/c`,
  `active_power_total`, `power_factor_total`, `frequency`,
  `energy_import_kwh`, `wifi_rssi`.
- **Graficos de serie temporal**: `active_power_total`,
  `current_a/b/c`, `voltage_a/b/c`, `temperature`.
- **Energia**: `energy_import_kwh` como contador (o ThingsBoard calcula o
  delta entre leituras); idem para `energy_export_kwh`.
- **Alarmes**: `meter_ok == false`, `phase_loss == true`,
  `voltage_sag == true`, `wifi_rssi < -85`.
- **Mapa/lista de dispositivos**: use o status `active` do ThingsBoard.

Para retencao de dados, ajuste o TTL de telemetria no device profile ou no
tenant profile do ThingsBoard. O banco do ThingsBoard (PostgreSQL/Cassandra)
guarda as series temporais usadas pelos widgets.

## Energia

O ATM90E36 possui registradores de energia, mas eles sao read/clear e a unidade
depende do `PL_constant`. Para simplificar o dashboard, o firmware integra
`Ptotal` e `Qtotal` a cada segundo:

- `energy_import_kwh` / `energy_export_kwh`;
- `energy_reactive_import_kvarh` / `energy_reactive_export_kvarh`.

Os acumuladores sao gravados na NVS a cada 5 minutos e antes de um reboot por
RPC. Uma queda de energia pode perder ate ~5 minutos de integracao. Como a
calibracao de potencia ainda nao foi feita, os valores sao indicativos.

Para zerar: RPC `resetEnergy` ou comando serial `x`.

## Comandos seriais

A UART0 (115200 8N1) continua disponivel para bancada:

| Tecla | Acao |
| ----- | ---- |
| `h` / `?` | Ajuda |
| `s` | Status (Wi-Fi, MQTT, medidor, energia, heap) |
| `p` | Forca publicacao no proximo ciclo |
| `w` | Reconecta Wi-Fi/MQTT |
| `e` | Mostra energia acumulada |
| `x` | Zera energia acumulada |

## Compilar e gravar

```powershell
cd FW

# ThingsBoard (default)
pio run
pio run -t upload

# Diagnostico (UART)
pio run -e smart-meter
pio run -e smart-meter -t upload

# Monitor serial
pio device monitor
```

A porta e a velocidade de upload estao fixadas em `platformio.ini`
(`upload_port = COM3`, 921600 baud). O monitor usa 115200 baud.

### Gravar manualmente com esptool

Os binarios do ambiente ThingsBoard ficam em
`.pio/build/smart-meter-tb/`:

```powershell
python "$env:USERPROFILE\.platformio\packages\tool-esptoolpy\esptool.py" `
  --chip esp32s3 --port COM3 --baud 921600 `
  --before default_reset --after hard_reset `
  write_flash --flash_mode qio --flash_size 8MB --flash_freq 80m `
  0x0     .pio/build/smart-meter-tb/bootloader.bin `
  0x8000  .pio/build/smart-meter-tb/partitions.bin `
  0xe000  "$env:USERPROFILE\.platformio\packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin" `
  0x10000 .pio/build/smart-meter-tb/firmware.bin
```

## Pinagem relevante

| Sinal | GPIO | Observacao |
| ----- | ---- | ---------- |
| LED_WIFI | 6 | ativo em nivel alto |
| LED_L1 | 7 | ativo em nivel alto |
| LED_L2 | 15 | ativo em nivel alto |
| LED_L3 | 16 | ativo em nivel alto |
| ATM90E36 SCLK | 12 | SPI |
| ATM90E36 MISO | 10 | SPI |
| ATM90E36 MOSI | 11 | SPI |
| ATM90E36 CS | 13 | SPI |
| ATM90E36 PM0 | 45 | GPIO alto = PM0 alto (normal) |
| ATM90E36 PM1 | 48 | GPIO alto = PM1 alto (normal) |
| OLED SDA | 40 | I2C (nao usado ainda) |
| OLED SCL | 41 | I2C (nao usado ainda) |

O mapeamento completo esta em `include/board_pins.h`.

### LED_WIFI

- apagado/pulso curto a cada 2 s: sem Wi-Fi;
- piscando 200 ms a cada 1 s: Wi-Fi ok, MQTT desconectado;
- aceso fixo: Wi-Fi + MQTT conectados.

### LEDs L1/L2/L3

Acendem quando a tensao da fase correspondente fica acima de
`phase_threshold_v` (padrao 30 V).

## Notas de hardware

### SDO/SDI (revisao da placa)

No ATM90E36, o pino **39 e SDO** (saida do medidor) e o pino **40 e SDI**
(entrada). Na primeira versao do PCB as nets `MOSI`/`MISO` ficaram invertidas
(U5.39 = MOSI, U5.40 = MISO): o ESP32 lia sempre `0xFFFF` (so o pull-up R50) e
o chip nunca recebia comandos. A correcao e cruzar as duas ligacoes entre o
U4 (ADuM1411) e o U5:

- U4.12 (VOC, saida) -> U5.40 (SDI)
- U4.11 (VID, entrada) -> U5.39 (SDO)

O prototipo atual foi corrigido com fios de rework; a proxima revisao do PCB
ja deve sair com essa troca.

### DMA_CTRL

Para o modo SPI (slave), o **DMA_CTRL** (U5 pino 36) precisa ficar em 0 V. No
PCB ele chega apenas ao **J9 pino 2**, sem pull-down; use um jumper entre
**J9 pino 2** e **J9 pino 11 (N)** ou um resistor de 10k para N.

Confirme tambem a alimentacao do lado isolado em **TP14 (+3V3PWR)** em relacao
a **N** (deve ser 3,3 V).

## Solucao de problemas

### Wi-Fi nao conecta

- Confirme que a rede e 2,4 GHz e que SSID/senha estao corretos.
- Veja o RSSI no monitor serial; abaixo de -85 dBm a conexao fica instavel.
- Teste com o roteador proximo e sem captive portal/autenticacao web.

### MQTT nao conecta

O firmware imprime `state=<codigo>`:

| State | Significado | O que verificar |
| ----- | ----------- | --------------- |
| `-4` | timeout | host/porta, firewall, DNS |
| `-2` | connect failed | host/porta, servidor no ar |
| `4` | bad credentials | token no campo username |
| `5` | unauthorized | access token invalido/expirado |

- ThingsBoard Cloud: `thingsboard.cloud:1883` (ou `8883` com TLS).
- Servidor local: use o IP da maquina, nao `localhost`.
- O token deve ser o **access token do dispositivo**, nao o token do tenant.

### Telemetria nao aparece

- Confirme `[TB] MQTT conectado` no serial.
- Em `Latest telemetry`, clique em atualizar; a primeira publicacao ocorre em
  ate `telemetry_interval_s` segundos.
- Para ver o JSON no serial, compile com
  `-DSM_DEBUG_TELEMETRY=1` em `build_flags` (ambiente `smart-meter-tb`).
- Verifique se o dispositivo nao esta com `meter_ok:false` (nesse caso so o
  heartbeat e publicado).

### `meter_ok:false` / ATM90E36 nao responde

- Confira as notas de hardware acima (SDO/SDI e DMA_CTRL).
- O firmware tenta reinicializar o medidor a cada 5 s.
- Use o ambiente `smart-meter` para o diagnostico completo pela UART.

### Payload maior que o buffer

Aumente `app::kJsonBufferSize` e `app::kMqttBufferSize` em
`include/app_config.h` (o default e 1536/2048 bytes).

### TLS

Para usar TLS, defina `SM_TB_USE_TLS 1` e normalmente `SM_TB_PORT 8883`.
Sem `SM_TB_CA_CERT`, o firmware usa `setInsecure()` (nao valida o certificado).
Para producao, configure o certificado CA em `include/secrets.h`.

## Proximas etapas

1. Validar as medicoes com sinal real (tensao e corrente).
2. Calibracao de tensao/corrente/potencia (Ugain/Igain/offsets).
3. Dashboard pronto para importacao no ThingsBoard.
4. OLED local e botao de configuracao.
5. Portal web para configuracao de Wi-Fi/ThingsBoard sem recompilar.
