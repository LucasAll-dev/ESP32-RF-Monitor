# Compilação

Use ESP-IDF 5.4.5 e alvo esp32. O projeto requer acesso ao registro de
componentes Espressif na primeira compilação. O lock fixa mDNS 1.16.1.
No Fish, carregue o export.fish e execute idf.py build e idf.py size.

O script scripts/dev.fish aceita setup, build, size, flash, monitor e
flash-monitor, com porta opcional. O padrão é /dev/ttyUSB0 a 115200 baud.
Flash e flash-monitor gravam bootloader, tabela e aplicação. Confira o
layout antes de usar. Para preservar bootloader e tabela existentes, grave
somente a aplicação com esptool no endereço 0x10000 após verificar o layout.
Não use erase-flash como etapa de build.
