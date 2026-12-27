# Armazenamento

A tabela reserva NVS em 0x9000, aplicação em 0x10000 e SPIFFS em 0x290000
com 0x170000 bytes. O firmware nunca formata automaticamente. Uma falha de
montagem deixa o serviço offline, mantendo os demais serviços disponíveis.
A aplicação preserva o namespace NVS monitor_ui e seus campos mode e boot_bios.

O serviço valida nomes, serializa acesso com mutex e limita conteúdo lógico
por categoria. Logs usam três slots de 16 KiB, lotes de até 768 bytes e
intervalo de 30 segundos. Wi-Fi, BLE e RF têm 128 KiB cada, diagnósticos
64 KiB. Os resumos são atualizados a cada cinco minutos. SYSTEM > STORAGE
mostra capacidade informada pelo ESP-IDF.

O teste cria um marcador de diagnóstico e um temporário próprio na primeira
execução. Após reiniciar verifica o marcador. A API gerenciada não acessa
/probe.txt. Escritas de substituição não são transacionais diante de queda
de energia. Faça backup antes de qualquer recuperação manual.
