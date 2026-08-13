# Lampada Inteligente ESP32

Projeto de faculdade, mas tratado como eu trataria qualquer firmware pequeno em produção: sensores lidos com validação, um estado central que decide o comportamento da lâmpada, e telemetria dupla para nunca depender de um único ponto de falha para ver o que o dispositivo está fazendo.

## O problema que o projeto resolve

A ideia é uma lâmpada que reage ao ambiente em vez de depender só de interruptor manual: ela liga sozinha quando escurece (leitura do LDR), deixa o usuário escolher a cor do LED RGB girando um potenciômetro, e tem um corte de segurança por temperatura — se o DHT ler algo fora da faixa seguro, o LED desliga e o buzzer avisa. Por cima disso, dá pra ligar/desligar o sistema tanto pelo botão físico quanto pelo dashboard do Arduino IoT Cloud, e cada leitura relevante do ciclo também é enviada pro Supabase.

## Por que Arduino IoT Cloud *e* Supabase, não só um dos dois

Cada um resolve um problema diferente e usar só um deixaria uma lacuna:

- **Arduino IoT Cloud** dá o dashboard pronto e a via de controle bidirecional — é o que permite ligar/desligar a lâmpada remotamente sem eu ter que construir um backend e um front só pra isso. Ótimo para operação em tempo real, ruim para histórico (não é isso que a ferramenta se propõe a guardar).
- **Supabase** entra como o lado de persistência: cada leitura do loop (temperatura, umidade, luminosidade, potenciômetro, cor, estado do buzzer/LED) vira uma linha em `iot_readings` via POST HTTP (`ArduinoHttpClient`, não `HTTPClient` — biblioteca diferente das que uso em outros projetos, mantida assim de propósito para não misturar dependências). Isso dá histórico consultável — dá pra rodar uma query e ver "quantas vezes o corte de temperatura disparou essa semana", coisa que o dashboard do IoT Cloud não oferece.

Na prática: IoT Cloud é a interface de controle, Supabase é o banco de dados de série temporal por trás.

## Botão físico via interrupção, não polling

O botão (GPIO10, `INPUT_PULLUP`) é lido por uma interrupção (`attachInterrupt` em `FALLING`), não checado a cada volta do `loop()`. Escolha deliberada: o `loop()` já tem um `delay(1000)` por causa do ritmo de leitura dos sensores e do envio ao IoT Cloud, então um clique no botão poderia ficar até 1 segundo sem resposta se dependesse só de polling. A interrupção captura o evento na hora; o debounce (300 ms via `millis()`) é resolvido depois, fora do contexto da ISR, pra manter a rotina de interrupção mínima.

## Decisão sobre o corte de temperatura

`TEMP_MAXIMA` está em `25.0`. Cheguei a deixar em `40.0` durante os testes de bancada pra não ficar disparando o buzzer toda hora com a temperatura ambiente do quarto, mas isso não devia ter ficado no código commitado como valor "de teste" — ou o projeto assume um limite de verdade, ou não assume nenhum. Sem nenhuma outra referência no enunciado do projeto justificando um valor mais alto, fico com `25.0` como o limite mais defensável para um corte de segurança chamado "perigo".

## Sobre o `setInsecure()` no upload pro Supabase

Em `enviarDadosSupabase()`, a conexão TLS usa `wifiClient.setInsecure()` — ou seja, não valida o certificado do servidor. É uma concessão consciente pra este protótipo (evita lidar com o certificado raiz da Supabase direto no firmware); numa versão de produção o caminho certo seria fixar a CA com `WiFiClientSecure::setCACert()` em vez de aceitar qualquer certificado apresentado pelo servidor. Deixei isso comentado no código também, no ponto exato onde acontece.

## Hardware

| Componente | Pino ESP32-S3 |
|---|---|
| Buzzer | GPIO21 |
| Botão físico | GPIO10 (INPUT_PULLUP) |
| DHT11/DHT22 | GPIO13 |
| Potenciômetro | GPIO2 |
| LDR | GPIO18 |
| LED RGB — R | GPIO4 |
| LED RGB — G | GPIO6 |
| LED RGB — B | GPIO5 |

## Como rodar

1. Copie `arduino_secrets.h.example` para `arduino_secrets.h` e preencha com dados reais: SSID, senha da rede, a device key do Arduino IoT Cloud e o host/chave anônima do Supabase. Esse arquivo é ignorado pelo Git (ver `.gitignore`) — nunca commitar credencial real.
2. Abra `Lampada_Inteligente_ESP32_jun12a.ino` na Arduino IDE ou no Arduino Cloud Editor, com a placa ESP32-S3 selecionada (`esp32:esp32:esp32s3`).
3. Instale as bibliotecas: `ArduinoIoTCloud`, `Arduino_ConnectionHandler`, `DHT sensor library`, `ArduinoHttpClient`, `ArduinoJson` (`WiFi` e `WiFiClientSecure` já vêm no core do ESP32).
4. Grave na placa.

`thingProperties.h` é gerado automaticamente pelo Arduino IoT Cloud (o comentário "DO NOT EDIT" no topo é literal) e sincroniza as variáveis `botaoCloud`, `ledCloud`, `temperaturaCloud`, `luminosidadeCloud` e `potenciometroCloud` com o dashboard — é por ele que dá pra acompanhar e controlar o sistema remotamente.
