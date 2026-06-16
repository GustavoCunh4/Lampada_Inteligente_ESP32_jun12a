# Lampada Inteligente ESP32

Projeto de uma lampada inteligente com ESP32-S3 integrada ao Arduino IoT Cloud.

O sistema usa sensores para controlar automaticamente um LED RGB, enviar dados para a nuvem e permitir controle remoto pelo dashboard do IoT Cloud.

## Recursos

- Controle liga/desliga pelo Arduino IoT Cloud
- Botao fisico para ativar ou desativar o sistema
- Leitura de temperatura e umidade com sensor DHT
- Leitura de luminosidade com LDR
- Controle de cor do LED RGB pelo potenciometro
- Buzzer de alerta em caso de temperatura fora da faixa segura
- Envio periodico das leituras para o Supabase

## Componentes

- ESP32-S3
- Sensor DHT11 ou DHT22
- LDR
- Potenciometro
- LED RGB
- Buzzer
- Botao
- Resistores e jumpers

## Configuracao

1. Copie `arduino_secrets.h.example` para `arduino_secrets.h`.
2. Preencha o nome da rede Wi-Fi, senha, chave do dispositivo no Arduino IoT Cloud e dados do Supabase.
3. Abra o sketch `Lampada_Inteligente_ESP32_jun12a.ino` na Arduino IDE ou Arduino Cloud Editor.
4. Selecione a placa ESP32-S3.
5. Instale as bibliotecas usadas no projeto:
   - ArduinoIoTCloud
   - Arduino_ConnectionHandler
   - DHT sensor library
   - ArduinoHttpClient
   - ArduinoJson
6. Envie o codigo para a placa.

## Arduino IoT Cloud

O arquivo `thingProperties.h` define as variaveis sincronizadas com o IoT Cloud:

- `botaoCloud`
- `ledCloud`
- `temperaturaCloud`
- `luminosidadeCloud`
- `potenciometroCloud`

Essas variaveis permitem acompanhar o estado do sistema e controlar a lampada pelo painel online.

## Funcionamento

Quando o ambiente esta escuro, a lampada liga automaticamente. A cor do LED RGB muda conforme o valor do potenciometro. Se a temperatura sair da faixa segura, o LED desliga e o buzzer e acionado.

As leituras tambem sao mostradas no monitor serial e enviadas periodicamente para o Supabase.
