// ==================================================
// BIBLIOTECAS
// ==================================================
#include "arduino_secrets.h"
#include "thingProperties.h"
#include "DHT.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoHttpClient.h>
#include <ArduinoJson.h>

// ==================================================
// SUPABASE
// ==================================================
const char* DEVICE_ID = "lampada-esp32-01";

// ==================================================
// PINOS DO PROJETO
// ==================================================
#define BUZZER_PIN 21
#define BOTAO_PIN 10
#define DHT_PIN 13
#define POT_PIN 2
#define LDR_PIN 18

#define LED_R_PIN 4
#define LED_G_PIN 6
#define LED_B_PIN 5

// ==================================================
// SENSOR DHT
// ==================================================
#define DHT_TYPE DHT11   // Troque para DHT22 se seu sensor for DHT22

DHT dht(DHT_PIN, DHT_TYPE);

// ==================================================
// CONFIGURAÇÕES DO SISTEMA
// ==================================================
const int LIMITE_LDR_ESCURO = 2000;

const float TEMP_MINIMA = 0.0;
const float TEMP_MAXIMA = 25.0;

const unsigned long INTERVALO_SUPABASE = 10000;

// ==================================================
// VARIÁVEIS LOCAIS
// ==================================================
bool sistemaAtivoLocal = true;

bool ledRGBLigado = false;
bool buzzerLigado = false;

bool ambienteEscuro = false;
bool perigoTemperatura = false;

float temperatura = 0.0;
float umidade = 0.0;

int valorLDR = 0;
int valorPotenciometro = 0;

int valorR = 0;
int valorG = 0;
int valorB = 0;

String corAtual = "Desligado";
String statusSistema = "Iniciando";

unsigned long ultimoEnvioSupabase = 0;

// ==================================================
// INTERRUPÇÃO DO BOTÃO
// ==================================================
volatile bool botaoPressionado = false;
unsigned long ultimoClique = 0;

void IRAM_ATTR interrupcaoBotao() {
  botaoPressionado = true;
}

// ==================================================
// SETUP
// ==================================================
void setup() {
  Serial.begin(115200);
  delay(1500);

  pinMode(BUZZER_PIN, OUTPUT);

  // Botão usando resistor interno pull-up
  // Ligação: um lado do botão no GPIO10 e outro lado no GND
  pinMode(BOTAO_PIN, INPUT_PULLUP);

  pinMode(LED_R_PIN, OUTPUT);
  pinMode(LED_G_PIN, OUTPUT);
  pinMode(LED_B_PIN, OUTPUT);

  dht.begin();

  attachInterrupt(
    digitalPinToInterrupt(BOTAO_PIN),
    interrupcaoBotao,
    FALLING
  );

  apagarLED();
  desligarBuzzer();

  initProperties();

  ArduinoCloud.begin(ArduinoIoTPreferredConnection);

  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();

  botaoCloud = true;
  ledCloud = false;
  temperaturaCloud = 0;
  luminosidadeCloud = 0;
  potenciometroCloud = 0;

  sistemaAtivoLocal = botaoCloud;

  Serial.println("==========================================");
  Serial.println(" LAMPADA INTELIGENTE - IOT CLOUD + SUPABASE");
  Serial.println("==========================================");
  Serial.println("Sistema iniciado.");
  Serial.println("Botao fisico no GPIO10 com INPUT_PULLUP.");
  Serial.println("==========================================");
}

// ==================================================
// LOOP PRINCIPAL
// ==================================================
void loop() {
  ArduinoCloud.update();

  verificarBotao();

  lerSensores();
  verificarCondicoes();
  controlarLampada();

  atualizarCloud();

  if (millis() - ultimoEnvioSupabase >= INTERVALO_SUPABASE) {
    enviarDadosSupabase();
    ultimoEnvioSupabase = millis();
  }

  mostrarMonitorSerial();

  delay(1000);
}

// ==================================================
// BOTÃO FÍSICO
// ==================================================
void verificarBotao() {
  if (botaoPressionado) {
    botaoPressionado = false;

    if (millis() - ultimoClique > 300) {
      sistemaAtivoLocal = !sistemaAtivoLocal;

      botaoCloud = sistemaAtivoLocal;

      Serial.println();
      Serial.println("BOTAO FISICO PRESSIONADO!");

      if (sistemaAtivoLocal) {
        Serial.println("Sistema reativado pelo botao.");
        statusSistema = "Sistema reativado pelo botao fisico";
      } else {
        Serial.println("Sistema desligado pelo botao.");
        statusSistema = "Sistema desligado pelo botao fisico";
        apagarLED();
        desligarBuzzer();
      }

      ultimoClique = millis();
    }
  }
}

// ==================================================
// LEITURA DOS SENSORES
// ==================================================
void lerSensores() {
  valorPotenciometro = analogRead(POT_PIN);
  valorLDR = analogRead(LDR_PIN);

  float leituraTemperatura = dht.readTemperature();
  float leituraUmidade = dht.readHumidity();

  if (isnan(leituraTemperatura) || isnan(leituraUmidade)) {
    Serial.println("Erro ao ler o sensor DHT.");
    statusSistema = "Erro ao ler DHT";
    perigoTemperatura = false;
    return;
  }

  temperatura = leituraTemperatura;
  umidade = leituraUmidade;
}

// ==================================================
// VERIFICAÇÃO DAS CONDIÇÕES
// ==================================================
void verificarCondicoes() {
  if (temperatura < TEMP_MINIMA || temperatura > TEMP_MAXIMA) {
    perigoTemperatura = true;
  } else {
    perigoTemperatura = false;
  }

  if (valorLDR < LIMITE_LDR_ESCURO) {
    ambienteEscuro = true;
  } else {
    ambienteEscuro = false;
  }
}

// ==================================================
// CONTROLE PRINCIPAL DA LÂMPADA
// ==================================================
void controlarLampada() {
  if (!sistemaAtivoLocal) {
    apagarLED();
    desligarBuzzer();
    statusSistema = "Sistema desligado";
    return;
  }

  if (perigoTemperatura) {
    apagarLED();
    ligarBuzzer();
    statusSistema = "Perigo! Desligar!";
    return;
  }

  desligarBuzzer();

  if (!ambienteEscuro) {
    apagarLED();
    statusSistema = "Ambiente claro - LED desligado";
    return;
  }

  definirCorPeloPotenciometro();
  aplicarCorRGB(valorR, valorG, valorB);

  statusSistema = "Ambiente escuro - LED ligado";
}

// ==================================================
// POTENCIÔMETRO CONTROLA A COR DO LED RGB
// Vermelho -> Laranja -> Branco -> Azul Turquesa -> Azul
// ==================================================
void definirCorPeloPotenciometro() {
  if (valorPotenciometro < 820) {
    valorR = 255;
    valorG = 0;
    valorB = 0;
    corAtual = "Vermelho";

  } else if (valorPotenciometro < 1640) {
    valorR = 255;
    valorG = 80;
    valorB = 0;
    corAtual = "Laranja";

  } else if (valorPotenciometro < 2460) {
    valorR = 255;
    valorG = 255;
    valorB = 255;
    corAtual = "Branco";

  } else if (valorPotenciometro < 3280) {
    valorR = 0;
    valorG = 255;
    valorB = 180;
    corAtual = "Azul Turquesa";

  } else {
    valorR = 0;
    valorG = 0;
    valorB = 255;
    corAtual = "Azul";
  }
}

// ==================================================
// FUNÇÕES DO LED RGB
// ==================================================
void aplicarCorRGB(int r, int g, int b) {
  analogWrite(LED_R_PIN, r);
  analogWrite(LED_G_PIN, g);
  analogWrite(LED_B_PIN, b);

  ledRGBLigado = true;
}

void apagarLED() {
  analogWrite(LED_R_PIN, 0);
  analogWrite(LED_G_PIN, 0);
  analogWrite(LED_B_PIN, 0);

  ledRGBLigado = false;

  valorR = 0;
  valorG = 0;
  valorB = 0;

  corAtual = "Desligado";
}

// ==================================================
// FUNÇÕES DO BUZZER
// ==================================================
// Use tone() para funcionar tanto com buzzer passivo quanto em muitos buzzers ativos
void ligarBuzzer() {
  tone(BUZZER_PIN, 1000);
  buzzerLigado = true;
}

void desligarBuzzer() {
  noTone(BUZZER_PIN);
  buzzerLigado = false;
}

// ==================================================
// ATUALIZA VARIÁVEIS DO ARDUINO IOT CLOUD
// ==================================================
void atualizarCloud() {
  temperaturaCloud = temperatura;
  luminosidadeCloud = valorLDR;
  potenciometroCloud = valorPotenciometro;
  ledCloud = ledRGBLigado;
}

// ==================================================
// ENVIA DADOS PARA O SUPABASE
// Usando ArduinoHttpClient, não HTTPClient
// ==================================================
void enviarDadosSupabase() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi desconectado. Nao foi possivel enviar ao Supabase.");
    return;
  }

  WiFiClientSecure wifiClient;
  // setInsecure() pula a validacao do certificado TLS do Supabase.
  // Aceitavel aqui porque isso e um prototipo de bancada; numa versao
  // de producao o certo seria fixar a CA raiz com wifiClient.setCACert(...)
  // em vez de aceitar qualquer certificado do servidor.
  wifiClient.setInsecure();

  HttpClient client = HttpClient(wifiClient, SUPABASE_HOST, 443);

  JsonDocument doc;

  doc["device_id"] = DEVICE_ID;
  doc["temperatura"] = temperatura;
  doc["umidade"] = umidade;
  doc["luminosidade"] = valorLDR;
  doc["potenciometro"] = valorPotenciometro;
  doc["led_on"] = ledRGBLigado;
  doc["buzzer_on"] = buzzerLigado;
  doc["sistema_ativo"] = sistemaAtivoLocal;
  doc["ambiente_escuro"] = ambienteEscuro;
  doc["perigo_temperatura"] = perigoTemperatura;
  doc["rgb_r"] = valorR;
  doc["rgb_g"] = valorG;
  doc["rgb_b"] = valorB;
  doc["cor_atual"] = corAtual;
  doc["status"] = statusSistema;

  String json;
  serializeJson(doc, json);

  client.beginRequest();
  client.post("/rest/v1/iot_readings");
  client.sendHeader("Content-Type", "application/json");
  client.sendHeader("apikey", SUPABASE_KEY);
  client.sendHeader("Authorization", "Bearer " + String(SUPABASE_KEY));
  client.sendHeader("Prefer", "return=minimal");
  client.sendHeader("Content-Length", json.length());
  client.beginBody();
  client.print(json);
  client.endRequest();

  int httpCode = client.responseStatusCode();
  String resposta = client.responseBody();

  if (httpCode == 201 || httpCode == 200 || httpCode == 204) {
    Serial.println("Dados enviados ao Supabase com sucesso.");
  } else {
    Serial.print("Erro ao enviar dados ao Supabase. HTTP: ");
    Serial.println(httpCode);
    Serial.print("Resposta: ");
    Serial.println(resposta);
  }

  client.stop();
}

// ==================================================
// MONITOR SERIAL
// ==================================================
void mostrarMonitorSerial() {
  Serial.println();
  Serial.println("========== MONITOR SERIAL ==========");

  Serial.print("Wi-Fi: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "CONECTADO" : "DESCONECTADO");

  Serial.print("Arduino IoT Cloud conectado: ");
  Serial.println(ArduinoCloud.connected() ? "SIM" : "NAO");

  Serial.print("Sistema geral: ");
  Serial.println(sistemaAtivoLocal ? "ATIVO" : "DESATIVADO");

  Serial.print("botaoCloud: ");
  Serial.println(botaoCloud ? "LIGADO" : "DESLIGADO");

  Serial.print("LED RGB: ");
  Serial.println(ledRGBLigado ? "ON / LIGADO" : "OFF / DESLIGADO");

  Serial.print("ledCloud: ");
  Serial.println(ledCloud ? "ON" : "OFF");

  Serial.print("Botao fisico: ");
  Serial.println(digitalRead(BOTAO_PIN) == LOW ? "PRESSIONADO" : "SOLTO");

  Serial.print("Temperatura: ");
  Serial.print(temperatura);
  Serial.println(" ºC");

  if (perigoTemperatura) {
    Serial.println("Perigo! Desligar!");
  } else {
    Serial.println("Temperatura dentro da faixa segura.");
  }

  Serial.print("Umidade: ");
  Serial.print(umidade);
  Serial.println(" %");

  Serial.print("Luminosidade LDR: ");
  Serial.println(valorLDR);

  Serial.print("luminosidadeCloud: ");
  Serial.println(luminosidadeCloud);

  Serial.print("Ambiente: ");
  Serial.println(ambienteEscuro ? "ESCURO" : "CLARO");

  Serial.print("Potenciometro: ");
  Serial.println(valorPotenciometro);

  Serial.print("potenciometroCloud: ");
  Serial.println(potenciometroCloud);

  Serial.print("Cor atual: ");
  Serial.println(corAtual);

  Serial.print("RGB atual: R=");
  Serial.print(valorR);
  Serial.print(" G=");
  Serial.print(valorG);
  Serial.print(" B=");
  Serial.println(valorB);

  Serial.print("Buzzer: ");
  Serial.println(buzzerLigado ? "ON / TOCANDO" : "OFF / DESLIGADO");

  Serial.print("Status: ");
  Serial.println(statusSistema);

  Serial.println("====================================");
}

// ==================================================
// CALLBACK DO ARDUINO IOT CLOUD
// Chamado automaticamente quando o switch do dashboard muda
// ==================================================
void onBotaoCloudChange() {
  sistemaAtivoLocal = botaoCloud;

  Serial.println();
  Serial.println("COMANDO RECEBIDO DO ARDUINO IOT CLOUD");

  if (sistemaAtivoLocal) {
    Serial.println("Sistema ligado pelo painel online.");
    statusSistema = "Sistema ligado pelo IoT Cloud";
  } else {
    Serial.println("Sistema desligado pelo painel online.");
    statusSistema = "Sistema desligado pelo IoT Cloud";
    apagarLED();
    desligarBuzzer();
  }
}
