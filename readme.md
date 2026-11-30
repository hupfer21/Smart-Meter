# Smart Meter

Medidor de energia elétrica **trifásico** inteligente e de baixo custo, baseado no CI de medição
**ATM90E36** e no **ESP32-S3**, com telemetria Wi-Fi/MQTT para o **ThingsBoard**. É o objeto de um
Trabalho de Conclusão de Curso de Engenharia Elétrica (UTFPR, Campus Medianeira), com fins
didáticos e de pesquisa.

![Render 3D da PCB](images/PCB_1.png)

> ⚠️ **Projeto em desenvolvimento, sem calibração.** As medições usam os ganhos de fábrica do
> ATM90E36 e são **apenas indicativas**, não têm valor fiscal. O lado analógico fica no potencial
> da rede elétrica: faça ensaios com transformador de isolamento e comece por baixa tensão.

## Características

| Item | Especificação |
|---|---|
| Rede | 127/220 V, 60 Hz, trifásica a 4 fios (3P4W) |
| Medição | ATM90E36 via SPI isolado (ADuM1411) |
| Tensão | divisor resistivo 7 × 240 kΩ / 1 kΩ (≈ 1681:1), entradas em **J7** (`N, L1, L2, L3`) |
| Corrente | TC **SCT-013** com burden 2 × 2,4 Ω (4,8 Ω diferencial), entradas em **J8** (`I1±, I2±, I3±, IN±`) |
| Microcontrolador | ESP32-S3-WROOM-1 (8 MB flash, sem PSRAM) |
| Alimentação | HLK-5M05 (AC/DC) + B0303S-1WR3 (DC/DC isolado) |
| Sinais isolados | PC817 para PM0/PM1 (GPIO45/48) |
| PCB | KiCad, 2 camadas, 78 × 90 mm |
| Grandezas | tensão, corrente (fases e neutro), potências ativa/reativa/aparente, fator de potência, frequência, THD, temperatura e energia acumulada |

## Estrutura do repositório

| Pasta | Conteúdo |
|---|---|
| [`FW/`](FW/README.md) | Firmware PlatformIO/Arduino do ESP32-S3 (driver do ATM90E36 + cliente ThingsBoard) |
| `PCB/` | Projeto KiCad (`PCB.kicad_pro`, 4 folhas de esquemático, layout), bibliotecas em `myLIB/` |
| `PCB/Gerber/`, `PCB/Gerber.zip` | Arquivos de fabricação (Gerber + furação) |
| `PCB/schematics/` | Esquemático em PDF |
| `PCB/PCB.csv`, `PCB/bom/ibom.html` | BOM e BOM interativa (abra o HTML no navegador) |
| `TCC/` | Proposta de TCC em LaTeX (abnTeX2, normas ABNT/UTFPR); PDF compilado em `TCC/main.pdf` |
| `MD50/` | Manual, catálogo e esquemas de ligação do medidor comercial MD50 (referência para comparação) |
| `images/` | Renders da placa |

## Firmware

O firmware em [`FW/`](FW/README.md) tem dois ambientes PlatformIO:

- `smart-meter-tb` (**padrão**): Wi-Fi + ThingsBoard MQTT, com telemetria, RPC, atributos
  compartilhados e energia acumulada persistida na NVS.
- `smart-meter`: firmware de diagnóstico de bancada pela UART, sem Wi-Fi (varredura e teste de
  estresse do SPI).

Início rápido:

```powershell
cd FW
Copy-Item include\secrets.example.h include\secrets.h   # preencha Wi-Fi e access token
pio run -e smart-meter-tb -t upload
pio device monitor
```

`include/secrets.h` está no `.gitignore` e nunca deve ser versionado. O ESP32-S3 só conecta em
redes Wi-Fi de 2,4 GHz. Chaves de telemetria, métodos RPC, pinagem e solução de problemas estão em
[`FW/README.md`](FW/README.md).

## Hardware

Abra `PCB/PCB.kicad_pro` no KiCad. Os arquivos de fabricação ficam em `PCB/Gerber.zip` e a lista
de componentes em `PCB/PCB.csv`.

![Camada superior da PCB](images/PCB_TOP.png)

Correções previstas para a próxima revisão da placa:

- pull-down em `DMA_CTRL` e pull-up de 10 kΩ no MISO/SDO;
- a placa atual tem um retrabalho nas linhas SDO/SDI do ATM90E36 (U5.39 ↔ U4.11 e
  U5.40 ↔ U4.12). Se o fio abrir, o MISO flutua e as leituras ficam aleatórias.

## TCC

```powershell
cd TCC
latexmk -pdf -interaction=nonstopmode main.tex
```

Os dados da capa (autor, orientador, título) ficam em `TCC/dados.tex`. Os arquivos intermediários
da compilação (`.aux`, `.log`, `.bbl`, `.toc`…) não são versionados.

## Estado atual

- ✅ Driver SPI do ATM90E36 validado no hardware (configuração para 60 Hz, checksums OK).
- ✅ Teste de estresse do SPI: 1,8 milhão de leituras em 110 s sem erros.
- ✅ Firmware ThingsBoard escrito (telemetria, RPC, atributos, energia acumulada).
- ⏳ Validação das medições com sinal real (tensão AC baixa conhecida, depois TC com carga).
- ⏳ Calibração (Ugain/Igain/offsets) e ensaios de exatidão comparando com o MD50.
- ⏳ Display OLED I2C, portal web de configuração do Wi-Fi e botão de configuração.

## Versionamento

Trabalho entra na `main` por pull request, com commits no padrão
[Conventional Commits](https://www.conventionalcommits.org/pt-br/v1.0.0/).
