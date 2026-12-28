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

## Credenciais locais de desenvolvimento

Para habilitar credenciais fixas, crie localmente
`main/dev_credentials.local.h` com as macros de string `RF_DEV_SSID`,
`RF_DEV_WIFI_PASSWORD` e `RF_DEV_ADMIN_PASSWORD`. Use uma senha Wi-Fi WPA2
de 8 a 63 caracteres e uma senha administrativa de até 24 caracteres.
O arquivo é ignorado pelo Git e deve permanecer privado.

A presença do arquivo seleciona o modo de desenvolvimento na configuração
do CMake. Execute `idf.py reconfigure` após criar ou remover o arquivo.
Sem ele, o firmware gera uma chave aleatória a cada inicialização.
Não distribua binários de desenvolvimento, pois contêm as credenciais.
