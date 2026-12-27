# ESP32-RF-Monitor

Firmware defensivo para ESP32 com monitoramento passivo Wi-Fi, BLE e RF,
interface OLED e administração web local autenticada. O nRF24L01 permite um
pacote fixo de teste entre dispositivos próprios, mediante confirmação física.

## Compilar

Use ESP-IDF 5.4.5 para ESP32. No Fish

```fish
cd ~/Downloads/ESP32-RF-Monitor
source ~/esp/esp-idf-v5.4.5/export.fish
idf.py build
```

Para gravar quando autorizado e acompanhar o serial

```fish
idf.py -p /dev/ttyUSB0 -b 115200 flash monitor
```

O comando padrão grava bootloader, tabela e aplicação. Consulte
[BUILD](docs/BUILD.md) para gravação somente da aplicação e cuidados com dados.
O gerenciador de componentes obtém esp\_mdns 1.16.1 do registro Espressif.

## Documentação

- [Arquitetura](docs/ARCHITECTURE.md) · [Hardware](docs/HARDWARE.md) · [Pinagem](docs/PINOUT.md)
- [Uso](docs/USER_GUIDE.md) · [RF](docs/RF_GUIDE.md) · [Web](docs/WEB_GUIDE.md)
- [Armazenamento](docs/STORAGE.md) · [Recuperação](docs/RECOVERY.md)
- [Build](docs/BUILD.md) · [Testes](docs/TESTS.md) · [Estado](docs/STATUS.md) · [Roteiro](docs/ROADMAP.md)

A pinagem e os namespaces NVS foram preservados. Créditos e licenças constam
em [NOTICE](NOTICE.md) e [LICENSE](LICENSE).
