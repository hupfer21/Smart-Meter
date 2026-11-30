# Contexto para agentes — Smart Meter

> Memória leve compartilhada entre agentes (os chats não ficam salvos).
> Leia ao começar. Atualize ao terminar, com trava. Máx ~60 linhas.

## O que é
Medidor de energia **trifásico** (127/220 V, 60 Hz, 3P4W) com CI **ATM90E36** e
**ESP32-S3-WROOM-1** (8 MB, sem PSRAM). PCB em **KiCad** (2 camadas, 78×90 mm),
firmware **PlatformIO/Arduino**, telemetria **MQTT/ThingsBoard**. `TCC/` tem a
proposta de TCC em LaTeX (abnTeX2, ABNT/UTFPR).

## Estrutura
- `FW/src/atm90e36.cpp` — driver SPI do ATM90E36 (validado; não reescrever sem motivo).
- `FW/src/main.cpp` — diagnóstico por UART (env `smart-meter`); `main_tb.cpp` — Wi-Fi +
  ThingsBoard (env `smart-meter-tb`, **default**). `include/`: registradores, pinos, `app_config.h`.
- `PCB/` — `PCB.kicad_pcb` + 4 folhas `.kicad_sch`, `Gerber/`, `bom/`, `schematics/`, `myLIB/`.
- `TCC/` — `main.tex`, `capitulos/`, `apendices/`, `referencias.bib`, `figuras/`.

## Como rodar / compilar / testar
```powershell
# `pio` NÃO está no PATH — use o caminho completo
cd FW
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e smart-meter    -t upload  # diagnóstico
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e smart-meter-tb -t upload  # ThingsBoard
cd ..\TCC
& "$env:LOCALAPPDATA\Programs\MiKTeX\miktex\bin\x64\latexmk.exe" -pdf -interaction=nonstopmode main.tex
```
Serial: COM3, upload 921600, monitor 115200; ler com pyserial em `dtr=False, rts=False`
(reset = pulso de 150 ms em `rts`).

## Estado atual
- ✅ Driver ATM90E36 **validado no hardware**: 1 MHz modo 0, registradores de fábrica,
  `CS0=0x522C` OK, `MMode0=0x1087` (60 Hz), `ConfigStart=0x8765` (medindo).
- ✅ Estresse SPI: 36 k leituras na varredura (100 k–1 MHz, modos 0/3) e **1,8 M leituras
  em 110 s com 0 erros**. No diagnóstico: `t` varredura, `l` teste longo, `h` ajuda.
- ⏳ **Medições não validadas com sinal real** e sem calibração (ganhos de fábrica
  `UgainA=0xCE40`, `IgainA=0x7530` → valores apenas indicativos).
- ✅ Firmware ThingsBoard escrito; não validado em campo.
- ✅ FW/, TCC/ e alterações de PCB versionados no PR #1 (`docs/atualiza-documentos-readme`), aguardando merge do humano.

## Decisões (e porquê)
- 2026-11-29: rede **60 Hz** → `MMode0 = 0x1087`; `0x0087` (fábrica) só é usado no probe.
- Tensão: **7 × 240 kΩ = 1,68 MΩ** com **1 kΩ para N** → divisor **≈1681:1** (127 V → ~76 mV).
  Entradas em **J7** (`N, L1, L2, L3`).
- Corrente: TC **SCT-013** com burden **2 × 2,4 Ω = 4,8 Ω** diferencial. Entradas em **J8**
  (`I1±, I2±, I3±, IN±`); neutro (IN) só para diagnóstico.
- Isolamento **ADuM1411** (SPI) + **PC817** (PM0/PM1, GPIO45/48, alto = normal); alimentação
  **HLK-5M05** + **B0303S-1WR3**.

## Próximos passos
- [ ] Validar medições com tensão AC baixa conhecida em L1–N e depois com TC + carga.
- [ ] Calibração por comparação (Ugain/Igain/offsets) e ensaios de exatidão.
- [ ] Decodificar `EnStatus0` completo no log (TASNoload, TVSNoload, CFxRevFlag).
- [ ] PCB rev. 2: pull-down em DMA_CTRL e pull-up 10 k no MISO/SDO.
- [ ] OLED I2C (SDA=40, SCL=41), portal web, ensaios comparativos, conteúdo do TCC.

## Cuidados / armadilhas
- **Rework SDO/SDI na placa atual:** U5.39 (SDO) ↔ U4.11 (VID) e U5.40 (SDI) ↔ U4.12 (VOC).
  Se o fio abrir, o MISO flutua e o log mostra valores **aleatórios** (não `0xFFFF`).
- `FW/include/secrets.h` é secreto e está no `.gitignore` — **nunca** versionar nem citar aqui.
- `.pio/` (build), `TCC/*.aux/.log/.bbl` e arquivos KiCad/Gerber são gerados — não editar;
  mudanças de PCB passam pelo KiCad e pelo usuário.
- **Rede elétrica:** o lado analógico fica no potencial da rede. Nenhum agente deve instruir
  teste energizado sem o usuário; use transformador de isolamento e comece por baixa tensão.

## Histórico
> Uma linha por sessão, mais recente no topo. Use `link.py contexto anota "<projeto>" "texto"`.
- 2026-11-30 14:17 **claude**: FW, TCC, BOM e PCB pendentes versionados; README reescrito em pt-BR (PR draft)
- 2026-11-29 19:21 **opencode**: contexto reescrito com o estado real (driver validado, estresse SPI, divisor 1681:1 e burden 4,8 ohm corrigidos)
