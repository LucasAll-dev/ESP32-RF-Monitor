# Recuperação

SELECT + BACK durante o boot restaura o modo OLED + Web. SELECT + BACK +
ACTION solicita Safe Boot sem rádios nessa inicialização. SYSTEM > RECOVERY
também solicita Safe Boot uma vez.

Em falha SPIFFS, tente Retry storage na web quando disponível. Não formate
automaticamente. Antes de restaurar uma partição, leia e verifique seu backup,
confirme a tabela e solicite autorização. Evite erase-flash e preserve NVS.
