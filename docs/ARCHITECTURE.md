# Arquitetura

main contém a inicialização, interface OLED, animação, serviços, HTTP, SPIFFS
e adaptador nRF24L01. components/monitor_support reúne TaskManager, NimBLE,
varredura passiva BLE, descoberta mDNS/SSDP e o adaptador Wi-Fi defensivo.
O componente Espressif mDNS é fixado no manifesto e no lock.

Uma tarefa de monitoramento coordena o scan passivo Wi-Fi e o acesso SPI RF.
O worker de serviços processa comandos, lotes de logs e resumos. A UI possui
seu próprio framebuffer de 1024 bytes e mutex. Consultas de espaço são feitas
fora da tarefa de desenho. HTTP e OLED usam serviços compartilhados.
Comandos e dados RF ficam restritos ao OLED.
