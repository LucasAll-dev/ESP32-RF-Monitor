# Créditos e atribuição

Esta distribuição deriva do firmware integrado do projeto
[Alexxdal/ESP32WifiPhisher](https://github.com/Alexxdal/ESP32WifiPhisher).
O código original é atribuído a Alessandro D'Alterio sob a licença MIT
reproduzida em LICENSE. Novas implementações são atribuídas a LucasAll-dev.

Foram adaptados os módulos TaskManager, NimBLE, varredura BLE e identificação
de anúncios, descoberta mDNS e SSDP e a conexão Wi-Fi. Os comentários de
proveniência da tabela de identificação BLE referenciam Marauder, GhostESP
e os números atribuídos da Bluetooth SIG. Identificações são heurísticas.
ESP-IDF e o componente espressif/mdns mantêm suas próprias licenças.
O gerenciador de componentes distribui a licença do componente em
managed_components após a instalação.

## Dependências e licenças

| Componente | Licença principal | Avisos e origem |
|---|---|---|
| ESP-IDF 5.4.5 | Apache-2.0 | [Licença e avisos do ESP-IDF](https://github.com/espressif/esp-idf/blob/v5.4.5/LICENSE) |
| FreeRTOS Kernel | MIT | [Licença do kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/blob/main/LICENSE.md) |
| Apache NimBLE | Apache-2.0 | [Licença NimBLE](https://github.com/apache/mynewt-nimble/blob/master/LICENSE) |
| cJSON | MIT | [Licença cJSON](https://github.com/DaveGamble/cJSON/blob/master/LICENSE) |
| lwIP | BSD | [Licença lwIP](https://github.com/lwip-tcpip/lwip/blob/master/COPYING) |
| espressif/mdns 1.16.1 | Apache-2.0 | [Projeto mDNS](https://github.com/espressif/esp-protocols/tree/master/components/mdns) |

As licenças principais foram conferidas nas cópias instaladas com o ESP-IDF
5.4.5 e o gerenciador de componentes. As dependências podem conter avisos
adicionais por arquivo e componentes de terceiros. Preserve os avisos e termos
distribuídos com cada dependência ao redistribuí-la.

As referências herdadas nos comentários de ble_identify.c citam Marauder,
GhostESP, Bluetooth SIG e documentação da Microsoft como fontes de
identificação. As classificações são heurísticas. Consulte os avisos das
fontes respectivas antes de reutilizar seus dados separadamente.
