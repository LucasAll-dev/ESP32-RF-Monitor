<div align="center">

**Português** | [English](README.en.md)

<img src="docs/assets/banner.svg" width="100%" alt="ESP32-RF-Monitor: circuitos e ondas de rádio">

<h1>ESP32-RF-Monitor</h1>

**Experimental embedded RF, Wi-Fi and BLE observation platform**

Plataforma educacional ESP32 para observação passiva, diagnóstico embarcado e administração local.

<a href="https://www.espressif.com/en/products/socs/esp32"><img alt="ESP32" src="https://img.shields.io/badge/ESP32-target-009688"></a> <a href="https://github.com/espressif/esp-idf/tree/v5.4.5"><img alt="ESP-IDF 5.4.5" src="https://img.shields.io/badge/ESP--IDF-5.4.5-blue"></a> <a href="https://en.wikipedia.org/wiki/C_(programming_language)"><img alt="C" src="https://img.shields.io/badge/language-C-00599C"></a> <a href="https://www.freertos.org/"><img alt="FreeRTOS" src="https://img.shields.io/badge/RTOS-FreeRTOS-7B42BC"></a> <a href="https://www.sparkfun.com/datasheets/Components/SMD/nRF24L01Pluss_Preliminary_Product_Specification_v1_0.pdf"><img alt="nRF24L01" src="https://img.shields.io/badge/radio-nRF24L01-E4A11B"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/blob/main/LICENSE"><img alt="License" src="https://img.shields.io/github/license/LucasAll-dev/ESP32-RF-Monitor"></a>

<a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml"><img alt="Build" src="https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml/badge.svg?branch=main"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/commits/main"><img alt="Last commit" src="https://img.shields.io/github/last-commit/LucasAll-dev/ESP32-RF-Monitor"></a>

<a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor"><img alt="Stars" src="https://img.shields.io/github/stars/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/forks"><img alt="Forks" src="https://img.shields.io/github/forks/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/issues"><img alt="Issues" src="https://img.shields.io/github/issues/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor"><img alt="Size" src="https://img.shields.io/github/repo-size/LucasAll-dev/ESP32-RF-Monitor"></a>

<p><a href="#overview">Visão geral</a> · <a href="#features">Funcionalidades</a> · <a href="#architecture">Arquitetura</a> · <a href="#hardware">Hardware</a> · <a href="#build">Compilação</a> · <a href="#validation">Validação</a> · <a href="#credits">Créditos</a></p>

</div>

## Índice

- [Visão geral](#overview)
- [Objetivos e funcionalidades](#features)
- [Interfaces e monitoramento](#interfaces)
- [Armazenamento persistente](#storage)
- [Arquitetura e tecnologias](#architecture)
- [Hardware e montagem](#hardware)
- [Instalação e compilação](#build)
- [Recuperação física](#recovery)
- [Consumo de memória](#memory)
- [Testes e validação](#validation)
- [Estrutura do repositório](#repository)
- [Roadmap e limitações](#roadmap)
- [Segurança e contribuições](#security)
- [Créditos e agradecimentos](#credits)
- [Licença e desenvolvedor](#developer)

<a name="overview"></a>

## Visão geral

O ESP32-RF-Monitor combina um ESP32, firmware em C com ESP-IDF e FreeRTOS,
OLED, potenciômetro e botões com um nRF24L01 opcional. A administração web
local e o armazenamento persistente complementam a interface física.

O projeto é experimental, educacional e voltado à pesquisa autorizada.
Ele observa atividade de rádio e diagnostica o sistema. A amostragem RF
não identifica a origem de um sinal nem mede alcance.

<a name="features"></a>

## Objetivos e funcionalidades

O objetivo é reunir observação passiva, diagnóstico e controles locais em um
firmware extensível. Use apenas em ambientes autorizados.

| Área | Recurso | Estado |
|---|---|---|
| Interface | OLED SSD1306, BIOS, botões e potenciômetro | Implementado |
| Interface | SH1106 por configuração de compilação | Implementado; validação física pendente |
| Wi-Fi | Varredura passiva periódica, informações de rede e conexão STA | Implementado |
| BLE | Varredura passiva NimBLE, lista limitada e identificação heurística | Implementado |
| RF | Amostragem de atividade por canal no nRF24L01 | Implementado |
| RF | Pacote fixo de teste entre dispositivos próprios | Implementado; confirmação no OLED |
| RF | Último resumo agregado persistido | Parcial; sem série temporal |
| Administração | HTTP local autenticado, modos e comandos não RF | Implementado |
| Sistema | NVS, SPIFFS, heap, tarefas, diagnósticos e Safe Boot | Implementado |
| Validação | Carga prolongada, armazenamento cheio e falha de energia | Aguardando testes |
| Expansão | RF2, microSD e CC1101 | Planejado |

O modo RF é exclusivo do OLED. A web não oferece comandos nem registros RF.

<a name="interfaces"></a>

## Interfaces e monitoramento

### OLED e controles

O framebuffer de 1024 bytes alimenta um OLED 128 × 64 por I²C. A BIOS
mostra versão, CPU, heap e estados na inicialização. O potenciômetro navega
pelas opções. SELECT abre ou confirma, BACK retorna e ACTION executa a ação
contextual. Em SETTINGS > DISPLAY é possível alternar a BIOS.

| Modo | Comportamento |
|---|---|
| OLED Only | Interface física e monitoramento; servidor web desligado |
| Web Only | Administração web; desenho OLED desativado |
| OLED + Web | As duas interfaces disponíveis |

### Web administrativa

Em OLED + Web, abra SETTINGS > WEB KEY e pressione ACTION. Conecte-se ao
AP exibido em SETTINGS > ACCESS POINT com a chave exibida. Abra `http://192.168.4.1` e informe
a mesma chave no campo de token. Em produção ela muda a cada boot e autentica a API
no cabeçalho `X-Admin-Token`. HTTP opera na rede WPA2 local, sem TLS.
Não exponha o serviço à internet.

Em Web Only, o OLED não exibe a nova chave após o reboot. Para obter uma
chave visível, restaure OLED + Web com SELECT + BACK durante o boot.

### Wi-Fi e BLE

O Wi-Fi usa varredura passiva periódica com tempo padrão do ESP-IDF e evita
sobreposição de scans. A web permite solicitar conexão STA com credenciais
fornecidas pelo operador. A descoberta mDNS/SSDP e o teste TCP do gateway
são ações diagnósticas. O NimBLE executa scan passivo e mantém uma lista
limitada. Identificações por anúncios são heurísticas.

### Pentest Lab e diagnósticos

O menu OLED **PENTEST LAB** reúne descoberta mDNS/SSDP, verificação TCP limitada
ao gateway, análise de anúncios Wi-Fi, contadores passivos de quadros de
gerenciamento e PMF, scanner BLE e relatórios locais. ACTION executa a consulta
e SELECT abre a lista de resultados de descoberta. O laboratório não expõe
rotas web nem inclui os módulos ofensivos da referência.

A serial a 115200 emite telemetria com a tag `diagnostics` a cada 30 segundos.
Na captura de hardware, o Wi-Fi encontrou 9 APs em duas varreduras sem falhas.
O BLE observou 3 dispositivos e 7 pacotes. O nRF24L01 falhou na confirmação
do registrador RF_CH e permaneceu indisponível. A causa física precisa de
verificação. Consulte [Diagnósticos dos rádios](docs/RADIO_DIAGNOSTICS.md) e
[Pentest Lab](docs/PENTEST_LAB.md).

### RF local

O nRF24L01 amostra atividade relativa por canal. Em MONITORING > RF STATUS,
ACTION abre o último resumo salvo, atualizado a cada cinco minutos.
SELECT abre a confirmação do pacote fixo de teste entre dispositivos próprios.
O pacote não tem autenticação criptográfica. Não há envio arbitrário de
mensagens nem acesso RF pela web.

<a name="storage"></a>

## Armazenamento persistente

O SPIFFS monta sem formatação automática. A partição bruta tem 0x170000 bytes
(1472 KiB). No teste da versão integrada de origem, o ESP-IDF informou
**1.378.241 bytes úteis**. O espaço disponível varia com os arquivos e a
coleta de lixo.

O serviço usa mutex, quotas por categoria, lotes e rotação de três slots
de log. SYSTEM > STORAGE mostra total, usado e disponível. O teste cria um
marcador de diagnóstico e um temporário na primeira execução, verifica
escrita, leitura, anexação e exclusão e confere o marcador no boot seguinte.
Esses testes foram aprovados na versão de origem. Substituições não são
transacionais em caso de perda de energia. As preferências NVS permanecem
no namespace `monitor_ui`.

<a name="architecture"></a>

## Arquitetura e tecnologias

O firmware usa C, ESP-IDF 5.4.5, FreeRTOS, NimBLE, TaskManager, HTTP,
SPIFFS, NVS e mDNS. O worker de serviços processa comandos e armazenamento;
a tarefa de monitoramento coordena scans Wi-Fi e o acesso ao rádio SPI.
A tarefa OLED usa I²C e lê controles GPIO/ADC. O servidor compartilha serviços
administrativos e não expõe RF.

```mermaid
flowchart TD
  E["ESP32 / FreeRTOS"] --> T["TaskManager"]
  T --> U["Interface OLED"]
  T --> S["Worker de serviços"]
  T --> M["Tarefa de monitoramento"]
  U --> I["I²C / OLED"]
  U --> G["GPIO / ADC"]
  U -->|"Comandos RF locais"| S
  W["Web HTTP autenticada"] -->|"Serviços sem RF"| S
  S --> N["NVS / SPIFFS"]
  S --> B["BLE / NimBLE"]
  M --> F["Wi-Fi passivo"]
  M --> R["SPI / nRF24L01"]
  S --> M
```

[Diagrama vetorial](docs/assets/architecture.svg) · [Arquitetura detalhada](docs/ARCHITECTURE.md)

<a name="hardware"></a>

## Hardware e montagem

**Necessário** ESP32 com flash de 4 MiB, OLED I²C 128 × 64, potenciômetro
e três botões. **Opcional** nRF24L01 RF1 para observação e teste RF.
RF2 e microSD têm pinos reservados, sem drivers operacionais. CC1101 é
uma possibilidade de expansão.

![Diagrama de pinagem](docs/assets/pinout.svg)

### Pinagem

| Componente | Função | GPIO |
|---|---|---|
| OLED | SDA | 21 |
| OLED | SCL | 22 |
| Potenciômetro | ADC1 | 34 |
| SELECT | Entrada | 25 |
| BACK | Entrada | 26 |
| ACTION | Entrada | 27 |
| nRF24L01 RF1 | CE | 4 |
| nRF24L01 RF1 | CSN | 5 |
| SPI | SCK | 18 |
| SPI | MISO | 19 |
| SPI | MOSI | 23 |
| nRF24L01 RF2* | CE | 16 |
| nRF24L01 RF2* | CSN | 17 |
| microSD* | CS | 32 |

* Pinos reservados para expansão. A tabela corresponde a `main/board.h`.

### Montagem

Use 3,3 V e GND comum. Alimente o nRF24L01 com fonte estável de 3,3 V,
nunca 5 V diretamente, e coloque desacoplamento próximo ao módulo. Ligue
o cursor do potenciômetro ao GPIO 34 e as extremidades a 3,3 V e GND.
Ligue os botões ao GND, com pull-up interno habilitado pelo firmware.
GPIO 34 é somente entrada e não tem pull-up interno. Verifique os pull-ups
I²C para 3,3 V e evite resistores externos que alterem os níveis de boot,
especialmente no GPIO 5. Confira a ligação antes de energizar.

<a name="build"></a>

## Instalação e compilação

Requer Git, Python, CMake, Ninja, compilador do sistema e ESP-IDF 5.4.5.
No Arch Linux, instale as dependências indicadas pelo
[guia da Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.4.5/esp32/get-started/linux-macos-setup.html).
O instalador do IDF baixa a toolchain. A primeira compilação obtém
`espressif/mdns` 1.16.1 pelo registro de componentes.

### Dependências no Arch Linux

Instale as ferramentas de host antes do instalador do IDF.

```bash
sudo pacman -S --needed git base-devel cmake ninja python python-pip flex bison gperf ccache dfu-util libusb fish
```

### Instalar

Os comandos abaixo instalam o IDF se ele ainda não estiver disponível.

```bash
git clone https://github.com/LucasAll-dev/ESP32-RF-Monitor.git
cd ESP32-RF-Monitor
git clone --recursive --branch v5.4.5 https://github.com/espressif/esp-idf.git ~/esp/esp-idf-v5.4.5
cd ~/esp/esp-idf-v5.4.5
./install.sh esp32
```


### Compilar no Fish

```fish
cd ~/Downloads/ESP32-RF-Monitor
source ~/esp/esp-idf-v5.4.5/export.fish
idf.py set-target esp32
idf.py build
idf.py size
```


Se o clone estiver em outro diretório, ajuste o primeiro `cd`. O script
`scripts/dev.fish` aceita `setup`, `build`, `size`, `flash`, `monitor` e
`flash-monitor`, com porta opcional.

### Gravar e monitorar

Confira a porta e o layout antes de gravar. O comando padrão grava
bootloader, tabela de partições e aplicação. Faça backup dos dados importantes.
Não execute erase-flash como parte da instalação.

```fish
idf.py -p /dev/ttyUSB0 -b 115200 flash monitor
```


Saia do monitor com Ctrl+]. Para gravação seletiva, consulte
[BUILD](docs/BUILD.md). No Linux, verifique a permissão de acesso à serial.

<a name="recovery"></a>

## Recuperação física

1. Pressione SELECT e BACK simultaneamente.
2. Pressione e solte EN.
3. Aguarde a inicialização.
4. Solte SELECT e BACK.

Essa sequência restaura OLED + Web na NVS. SELECT + BACK + ACTION no boot
solicita Safe Boot, sem rádios nessa inicialização. SYSTEM > RECOVERY também
solicita Safe Boot uma vez. Consulte [RECOVERY](docs/RECOVERY.md).

<a name="memory"></a>

## Consumo de memória

Medições do build ESP-IDF 5.4.5 do commit `9d7e1a9`, versão 1.3.0.
São valores estáticos, sem estimativa de heap em execução.

| Recurso | Usado | Limite | Uso |
|---|---:|---:|---:|
| Binário da aplicação | 1.210.480 B (0x127870) | 2.621.440 B | 46,18% |
| DRAM estática | 65.008 B | 124.580 B | 52,18% |
| IRAM | 114.906 B | 131.072 B | 87,67% |

A flash física é de 4 MiB. O binário da aplicação ocupa 28,86% desse total;
as demais partições e o bootloader também usam flash. Os limites de RAM
são os apresentados por `idf.py size` e refletem reservas do build.

<a name="validation"></a>

## Testes e validação

O build local e a compilação de um clone limpo passaram com ESP-IDF 5.4.5.
O workflow [ESP-IDF build](https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml)
compila e executa `idf.py size` em pushes para main, pull requests e
acionamento manual. O resultado exibido no badge é fornecido pelo GitHub.

A aplicação atual foi gravada no ESP32 e o hash foi verificado. A serial
confirmou inicialização de Wi-Fi, BLE e SPIFFS, incluindo o teste de
persistência. O nRF24L01 não passou na verificação SPI. A navegação física
dos menus e a recuperação continuam pendentes de teste pelo operador.
Também faltam testes prolongados de rotação, concorrência, flash cheia e
perda de energia.
Consulte [TESTS](docs/TESTS.md).

<a name="repository"></a>

## Estrutura do repositório

```text
main/                       Firmware and interfaces
components/monitor_support/  Wi-Fi, BLE, discovery and task support
docs/                       Guides and SVG diagrams
scripts/dev.fish            Development commands
.github/workflows/          CI build
CMakeLists.txt              ESP-IDF project
partitions.csv              Flash layout
sdkconfig.defaults          Default target configuration
dependencies.lock           Managed component versions
```

As capturas reais podem ser adicionadas em [screenshots](docs/assets/screenshots/README.md).
Nenhuma fotografia do dispositivo é apresentada nesta versão.

<a name="roadmap"></a>

## Roadmap e limitações

- [x] OLED, BIOS e controles físicos
- [x] Monitoramento Wi-Fi e BLE
- [ ] Validar o nRF24L01 em hardware
- [x] Web administrativa, NVS e SPIFFS
- [x] Último resumo RF local no OLED
- [ ] Validar fisicamente a distribuição atual e o SH1106
- [ ] Implementar RF2 e microSD
- [ ] Avaliar suporte futuro a CC1101
- [ ] Melhorar gráficos e avaliar otimizações de memória
- [ ] Ampliar testes automatizados e de longa duração
- [ ] Avaliar proteção transacional contra perda de energia

A web não usa TLS. O histórico RF guarda apenas o último resumo, e o
pacote de teste não autentica o dispositivo par. RF2, microSD e CC1101
não estão operacionais.

<a name="security"></a>

## Segurança e contribuições

Use apenas em redes e dispositivos autorizados. A chave web é exibida no
OLED, muda a cada boot e protege o acesso na rede WPA2 local. Não publique
tokens, credenciais, dumps ou dados de terceiros. Não exponha o servidor à
internet. Siga a regulamentação local de radiofrequência.

Contribuições devem preservar a pinagem e os dados persistentes. Consulte
[CONTRIBUTING](CONTRIBUTING.md), [SECURITY](SECURITY.md) e [AGENTS](AGENTS.md).

<a name="credits"></a>

## Créditos e agradecimentos

O ESP32-RF-Monitor foi desenvolvido a partir de componentes do projeto
[ESP32WifiPhisher](https://github.com/Alexxdal/ESP32WifiPhisher), criado e
mantido por seus respectivos autores e colaboradores. O aviso MIT original
identifica Alessandro D'Alterio.

Esta adaptação independente é direcionada ao monitoramento passivo,
diagnóstico embarcado, experimentação RF e interfaces físicas e
administrativas. Os créditos do código original permanecem com seus
respectivos autores. As novas implementações, adaptações de hardware,
integração OLED, controles físicos, armazenamento e ferramentas RF locais
são desenvolvidas por LucasAll-dev, conforme o histórico e os componentes
modificados. Não há vínculo, aprovação ou parceria declarada com os autores
originais.

O projeto usa ESP-IDF (Apache-2.0), FreeRTOS (MIT), NimBLE (Apache-2.0),
cJSON (MIT), lwIP (BSD) e espressif/mdns (Apache-2.0). As dependências
mantêm seus avisos próprios. Consulte [NOTICE](NOTICE.md) para atribuições
e links de licença. A identificação BLE usa referências heurísticas de
Marauder, GhostESP e Bluetooth SIG.

<a name="developer"></a>

## Licença e desenvolvedor

O código original é distribuído sob a licença [MIT](LICENSE), com seu aviso
de copyright preservado. Dependências seguem suas próprias licenças.

Novas implementações por [LucasAll-dev](https://github.com/LucasAll-dev).
