/*
 * CÓDIGO DO ESP 2 (CLIENTE-SERVIDOR / BIOMETRIA)
 */

// --- Bibliotecas ---
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPClient.h>
#include <Adafruit_Fingerprint.h>
#include <SoftwareSerial.h>
#include "secrets.h"

// --- Credenciais de Wi-Fi ---
// Credenciais carregadas via secrets.h (copie secrets.example.h para secrets.h)

// --- Configuração de IP Estático (ESP 2) ---
IPAddress ipEstatico(192, 168, 137, 202); // IP deste ESP
IPAddress gateway(192, 168, 137, 1);    // IP do PC (Gateway)
IPAddress subnet(255, 255, 255, 0); 
IPAddress dns(192, 168, 137, 1);

// IP Fixo do ESP 1 (Mestre)
#define IP_MESTRE "http://192.168.137.201"

ESP8266WebServer server(80); // servidor web

// --- Configuração do Sensor Biométrico (AS608) ---
SoftwareSerial mySerial(D5, D6);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// --- FLAGS DE CONTROLE ---
bool modoCadastro = false; 
bool apagarAgora = false;
bool excluirAgora = false;
int idParaAcao = 0;        

// --- Temporizador Não-Bloqueante ---
unsigned long proximoEnvio = 0;
const long cooldownSucesso = 5000;
const long cooldownFalha = 3000;

// --- Funções de Gestão (HTTP) ---
void excluirDigital(int id) {
  Serial.print("Executando exclusão do ID #");
  Serial.println(id);
  uint8_t p = finger.deleteModel(id);
  if (p == FINGERPRINT_OK) {
    Serial.println("Digital excluída com sucesso!");
    server.send(200, "text/plain", "ID " + String(id) + " excluido.");
  } else {
    Serial.println("Falha ao excluir digital.");
    server.send(500, "text/plain", "Falha ao excluir ID " + String(id));
  }
}

void apagarBancoDeDados() {
  Serial.println("Executando exclusão (via flag)...");
  uint8_t p = finger.emptyDatabase();
  if (p == FINGERPRINT_OK) {
    Serial.println("Banco de dados apagado com sucesso!");
    server.send(200, "text/plain", "Banco de dados apagado.");
  } else {
    Serial.println("Falha ao apagar banco de dados.");
    server.send(500, "text/plain", "Falha ao apagar.");
  }
}

void cadastrarDigital(int id) {
  Serial.println("--- Modo de Cadastro Ativado ---");
  Serial.print("Recebido comando para cadastrar no ID #");
  Serial.println(id);

  Serial.println("Aproxime o dedo do sensor...");
  while (finger.getImage() != FINGERPRINT_OK);
  
  uint8_t p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    Serial.println("Erro na imagem.");
    return;
  }
  Serial.println("Imagem 1 capturada. Tire o dedo.");
  delay(2000);
  while (finger.getImage() != FINGERPRINT_NOFINGER);

  Serial.println("Aproxime o MESMO dedo novamente...");
  while (finger.getImage() != FINGERPRINT_OK);
  
  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    Serial.println("Erro na imagem 2.");
    return;
  }
  Serial.println("Imagem 2 capturada.");

  p = finger.createModel();
  if (p != FINGERPRINT_OK) {
    Serial.println("Erro ao criar o modelo.");
    return;
  }
  Serial.println("Modelo criado.");

  p = finger.storeModel(id);
  if (p != FINGERPRINT_OK) {
    Serial.println("Erro ao salvar no sensor.");
    return;
  }
  
  Serial.println("--- SUCESSO! ---");
  Serial.print("Digital cadastrada no ID #");
  Serial.println(id);
}


// --- CALLBACKS (Ouve o ESP 1 via HTTP) ---
void handleCadastrar() {
  if (server.hasArg("id")) {
    String idStr = server.arg("id");
    idParaAcao = idStr.toInt();
    modoCadastro = true;
    server.send(200, "text/plain", "Comando CADASTRAR recebido. ID: " + idStr);
  } else {
    server.send(400, "text/plain", "Erro: Falta o ID");
  }
}

void handleExcluir() {
  if (server.hasArg("id")) {
    String idStr = server.arg("id");
    idParaAcao = idStr.toInt();
    excluirAgora = true;
    server.send(200, "text/plain", "Comando EXCLUIR recebido. ID: " + idStr);
  } else {
    server.send(400, "text/plain", "Erro: Falta o ID");
  }
}

void handleApagarTudo() {
  apagarAgora = true;
  server.send(200, "text/plain", "Comando APAGAR TUDO recebido.");
}

// --- SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("ESP 2 (Cliente/Biometria) V22.1 (HTTP no PC)");

  finger.begin(57600);
  delay(500);
  if (finger.verifyPassword()) {
    Serial.println("Sensor biométrico encontrado!");
  } else {
    Serial.println("Sensor biométrico NÃO encontrado.");
    while (1) { delay(1); }
  }
  
  Serial.print("A ligar-se ao Hotspot do PC: ");
  Serial.println(WIFI_SSID);
  
  if (!WiFi.config(ipEstatico, gateway, subnet, dns)) {
    Serial.println("Falha ao configurar o IP Estático!");
  }
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi Conectado!");
  Serial.print("IP (Fixo): ");
  Serial.println(WiFi.localIP()); // Deve ser 192.168.137.202
  
  // Inicia o Servidor Web
  server.on("/cadastrar", HTTP_GET, handleCadastrar);
  server.on("/excluir", HTTP_GET, handleExcluir);
  server.on("/apagar_tudo", HTTP_GET, handleApagarTudo);
  server.begin();
  
  Serial.println("Pronto para ler a digital e receber comandos...");
}

// --- LOOP (NÃO-BLOQUEANTE) ---
void loop() {
  server.handleClient();
  
  if (modoCadastro) {
    cadastrarDigital(idParaAcao);
    modoCadastro = false;
  }
  if (apagarAgora) {
    apagarBancoDeDados();
    apagarAgora = false;
  }
  if (excluirAgora) {
    excluirDigital(idParaAcao);
    excluirAgora = false;
  }

  if (millis() > proximoEnvio) {
    getFingerprintID();
    proximoEnvio = millis() + 500; 
  }
}

// --- Função de Leitura (Envia Falhas) ---
void getFingerprintID() {
  uint8_t p = finger.getImage();
  if (p != FINGERPRINT_OK)  return; 

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK)  return;

  p = finger.fingerSearch(); 
  
  WiFiClient client;
  HTTPClient http;
  String url = "";

  if (p == FINGERPRINT_OK) {
    // --- SUCESSO ---
    Serial.print("Digital encontrada! ID #");
    Serial.print(finger.fingerID);
    Serial.println(". A enviar comando HTTP para o Mestre...");
    
    url = String(IP_MESTRE) + "/abrir_bio?id=" + String(finger.fingerID);
    
    if (http.begin(client, url)) {
      int httpCode = http.GET();
      if (httpCode > 0) {
        Serial.printf("Resposta do Mestre (HTTP %d): %s\n", httpCode, http.getString().c_str());
        proximoEnvio = millis() + cooldownSucesso; 
      } else {
        Serial.printf("ERRO: Falha ao ligar ao Mestre! [HTTP code: %d]\n", httpCode);
      }
      http.end();
    }

  } else if (p == FINGERPRINT_NOTFOUND) {
    // --- FALHA ---
    Serial.println("Digital nao encontrada. A enviar FALHA para o Mestre...");
    
    url = String(IP_MESTRE) + "/falha_bio";
    
    if (http.begin(client, url)) {
      int httpCode = http.GET();
      if (httpCode > 0) {
        Serial.printf("Resposta do Mestre (HTTP %d): %s\n", httpCode, http.getString().c_str());
        proximoEnvio = millis() + cooldownFalha; 
      } else {
        Serial.printf("ERRO: Falha ao ligar ao Mestre! [HTTP code: %d]\n", httpCode);
      }
      http.end();
    }
  }
}