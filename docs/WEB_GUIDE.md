# Interface web

No modo OLED + Web, consulte SETTINGS > ACCESS POINT para ver o SSID,
o endereço IP e os estados do AP e DHCP. Em SETTINGS > WEB KEY, pressione
ACTION para exibir a senha administrativa ativa. No modo de produção padrão,
uma chave aleatória é gerada a cada inicialização e também é usada no Wi-Fi.

Conecte-se ao AP com WPA2-PSK, abra http://192.168.4.1 na porta 80 e informe
a senha administrativa no campo da página. As APIs usam o cabeçalho
`X-Admin-Token`. No modo OLED Only e no Safe Boot, o servidor fica desabilitado.
As ferramentas RF permanecem exclusivas do OLED.

## Desenvolvimento local

Uma configuração local ignorada pelo Git permite usar SSID e senhas fixos.
Consulte [BUILD.md](BUILD.md). A senha administrativa pode ser diferente da
senha Wi-Fi nesse modo. Use credenciais de teste somente em ambiente controlado.
O HTTP não utiliza TLS.
