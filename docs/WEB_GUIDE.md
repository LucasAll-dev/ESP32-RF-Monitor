# Interface web

No modo OLED + Web, conecte-se ao AP RF-MON-XXXX. Em SETTINGS > WEB KEY,
pressione ACTION para exibir a chave. Ela é a senha WPA2 e o token desta
inicialização. Abra http://192.168.4.1, informe o token e selecione Status.
O cabeçalho X-Admin-Token autentica as APIs. A chave muda a cada boot.

O modo OLED Only e o Safe Boot desabilitam o servidor. HTTP deve permanecer
na rede local protegida. A interface não oferece comandos ou dados RF.
