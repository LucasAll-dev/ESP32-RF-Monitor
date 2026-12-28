# Testes

A distribuição foi compilada com ESP-IDF 5.4.5 para ESP32. O build verifica
o tamanho da aplicação contra a partição. O workflow repete build e size.

Os testes físicos da versão integrada anterior confirmaram montagem SPIFFS,
escrita, leitura, anexação, exclusão e persistência após boot. O histórico
desses testes pertence ao projeto de origem. A migração não gravou a placa.
É necessário validar na placa a nova identidade, o adaptador Wi-Fi e os
controles. Também faltam testes prolongados de quotas, rotação e falha de energia.

## Build da migração

A aplicação ocupa 0x127870 bytes da partição de 0x280000. O relatório size
indicou 65008 bytes de DRAM e 114906 bytes de IRAM. A sintaxe do script Fish
foi verificada com fish -n.

## AP e HTTP em desenvolvimento local

Com ESP-IDF 5.4.5, a aplicação foi compilada e gravada na partição de
aplicação. O monitor serial confirmou AP WPA2-PSK com SSID ESP32-RF-Monitor,
IP 192.168.4.1, DHCP iniciado e servidor HTTP na porta 80. O SPIFFS montou
com escritas controladas e o teste de persistência reportou persist_ok.
A gravação não incluiu apagamento total, NVS ou SPIFFS.

A autenticação HTTP por um cliente externo e a apresentação visual dos novos
campos no OLED ainda requerem verificação física. O modo de produção foi
compilado separadamente sem o arquivo local de credenciais.
