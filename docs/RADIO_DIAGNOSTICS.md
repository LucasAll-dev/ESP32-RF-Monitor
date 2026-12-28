# Diagnósticos dos rádios

A serial a 115200 emite linhas com a tag `diagnostics` após aproximadamente 5 segundos e a cada 30 segundos. A atividade RF é uma contagem de canais com RPD ativo, não uma medida em dBm. BLE informa dispositivos e pacotes no intervalo da tabela de observação.

## Verificação em hardware

Na captura de 40 segundos, o Wi-Fi encontrou 9 APs em duas varreduras concluídas, sem falhas registradas. A estação estava desconectada. O scanner BLE observou 3 dispositivos e 7 pacotes na última amostra.

O nRF24L01 não passou na leitura de confirmação do registrador RF_CH. A escrita de 0x2a foi seguida de leitura 0x00. O firmware marcou RF indisponível e não executou amostragens ou transmissões. Verificar alimentação de 3,3 V, GND comum, continuidade de SCK 18, MISO 19, MOSI 23 e CSN 5, e o módulo. CE está no GPIO4. Desligar a alimentação antes de alterar conexões. A causa elétrica permanece sem confirmação.

O heap mínimo observado foi 74.732 bytes. A captura curta não valida estabilidade prolongada.
