/*
 * CÓDIGO FINAL DO ESP 1 (SERVIDOR / MESTRE / GATEWAY)
 */

// --- Bibliotecas ---
#include <ESP8266WiFi.h> 
#include <ESP8266WebServer.h>
#include <Keypad.h>
#include <Servo.h> 
#include <Firebase_ESP_Client.h> 
#include <EEPROM.h> 
#include <ESP8266HTTPClient.h>
#include "secrets.h"

// --- 1. CONFIGURAÇÕES DE REDE E FIREBASE ---
// Credenciais carregadas via secrets.h (copie secrets.example.h para secrets.h)
#define CAM_HOST "http://192.168.137.200" // IP Fixo da Câmara
#define BIO_HOST "http://192.168.137.202" // IP Fixo da Biometria

// --- Configuração de IP Estático (ESP 1) ---
IPAddress ipEstatico(192, 168, 137, 201); // IP deste ESP
IPAddress gateway(192, 168, 137, 1);    // IP do PC (Gateway)
IPAddress subnet(255, 255, 255, 0); 
IPAddress dns(192, 168, 137, 1);        // Usar o PC como DNS

// --- 2. OBJETOS GLOBAIS ---
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
ESP8266WebServer server(80); 

// --- 4. Configurações do Hardware e EEPROM ---
#define SERVO_PIN 16
String SENHA_PADRAO = "123";
String SENHA_CORRETA; 
Servo meuServo;
String digitado = "";
#define EEPROM_SIZE 64
#define MAX_PASS_LEN 16
#define ADDR_FLAG 0
#define ADDR_PASS_START 1

// --- 5. VARIÁVEIS DE CONTROLE (FLAGS) ---
bool portaEstaAberta = false;
unsigned long tempoPortaAberta = 0;
const long tempoManterPortaAberta = 3000;
bool logPendente = false;
String logPath = "";
String logMensagem = "";
bool fotoCameraPendente = false;
String tipoFoto = "";

// Configuração do Teclado
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1', '2', '3', 'A'}, {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'}, {'*', '0', '#', 'D'}
};
byte rowPins[ROWS] = {5, 4, 0, 2};
byte colPins[COLS] = {14, 12, 13, 15};
Keypad customKeypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// --- 6. FUNÇÕES DE EEPROM ---
void carregarSenha() {
  EEPROM.begin(EEPROM_SIZE);
  Serial.println("Carregando senha da EEPROM...");
  if (EEPROM.read(ADDR_FLAG) == 0xAA) {
    SENHA_CORRETA = "";
    int len = EEPROM.read(ADDR_PASS_START);
    for (int i = 0; i < len; i++) {
      SENHA_CORRETA += (char)EEPROM.read(ADDR_PASS_START + 1 + i);
    }
    Serial.print("Senha personalizada carregada: ");
    Serial.println(SENHA_CORRETA);
  } else {
    Serial.println("Nenhuma senha personalizada. Usando senha padrão.");
    SENHA_CORRETA = SENHA_PADRAO;
  }
}

void salvarNovaSenha(String novaSenha) {
  if (novaSenha.length() > MAX_PASS_LEN) {
    Serial.println("ERRO: Senha muito longa (Max 16).");
    return;
  }
  Serial.print("Salvando nova senha na EEPROM: ");
  Serial.println(novaSenha);
  EEPROM.write(ADDR_FLAG, 0xAA);
  EEPROM.write(ADDR_PASS_START, novaSenha.length());
  for (int i = 0; i < novaSenha.length(); i++) {
    EEPROM.write(ADDR_PASS_START + 1 + i, novaSenha[i]);
  }
  if (EEPROM.commit()) {
    Serial.println("Senha salva com sucesso!");
    SENHA_CORRETA = novaSenha;
  } else {
    Serial.println("ERRO: Falha ao salvar (commit) na EEPROM.");
  }
}

// --- 7. FUNÇÃO DE LOG NO FIREBASE ---
void logEventToFirebase(String path, String message) {
  if (WiFi.status() != WL_CONNECTED) return;
  if (!Firebase.ready()) return;

  Serial.print("Logando no Firebase: ");
  Serial.println(message);

  FirebaseJson json;
  json.set("message", message);
  FirebaseJson sv_timestamp;
  sv_timestamp.set(".sv", "timestamp");
  json.set("timestamp", sv_timestamp);

  String fullPath = "/logs/" + path;
  
  if (Firebase.RTDB.pushJSON(&fbdo, fullPath, &json)) {
    Serial.println("Log salvo com sucesso.");
  } else {
    Serial.println("ERRO ao salvar log:");
    Serial.println(fbdo.errorReason());
  }
}

// --- 8. Funções de Ação ---
void acionarServo() {
  if (!portaEstaAberta) {
    Serial.println("ACIONANDO! Abrindo...");
  } else {
    Serial.println("Porta já estava aberta. Reiniciando o timer...");
  }
  meuServo.write(180);
  portaEstaAberta = true;
  tempoPortaAberta = millis();
}

// --- Envia comando HTTP para Biometria ---
void enviarComandoBio(String comando) {
  String url = String(BIO_HOST) + comando;
  Serial.print("Enviando comando para Biometria: ");
  Serial.println(url);

  WiFiClient client;
  HTTPClient http;
  
  http.begin(client, url);
  http.setTimeout(5000);
  int httpCode = http.GET(); 

  if (httpCode > 0) {
    Serial.printf("Resposta da Biometria (HTTP %d): %s\n", httpCode, http.getString().c_str());
  } else {
    Serial.printf("ERRO: Falha ao ligar à Biometria! [HTTP code: %d]\n", httpCode);
  }
  http.end();
}

// Envia comando HTTP para o ESP 3 (Câmara)
void enviarComandoCamera(String tipo) {
  String url = String(CAM_HOST) + "/tirar_foto?tipo=" + tipo;
  Serial.print("A aceder à câmara (Tipo: ");
  Serial.print(tipo);
  Serial.print(")... ");
  Serial.println(url);

  WiFiClient client;
  HTTPClient http;
  
  http.begin(client, url);
  http.setTimeout(5000);
  int httpCode = http.GET(); 

  if (httpCode > 0) {
    Serial.printf("Resposta da Câmara (HTTP %d): %s\n", httpCode, http.getString().c_str());
  } else {
    Serial.printf("ERRO: Falha ao ligar à câmara! [HTTP code: %d]\n", httpCode);
  }
  http.end();
}


// --- CALLBACKS (Ouve o ESP 2 via HTTP) ---
void handleAbrirBiometria() {
  Serial.println("--- COMANDO HTTP RECEBIDO (Biometria SUCESSO) ---");
  
  String idStr = server.arg("id");
  Serial.print("ID da Biometria: ");
  Serial.println(idStr);
  
  acionarServo(); 
  
  logPath = "aberturas";
  logMensagem = "Porta aberta por Biometria (ID: " + idStr + ")";
  logPendente = true;
  tipoFoto = "ABERTURA";
  fotoCameraPendente = true;

  server.send(200, "text/plain", "Comando recebido. A processar.");
}

void handleFalhaBiometria() {
  Serial.println("--- COMANDO HTTP RECEBIDO (Biometria FALHA) ---");
  
  logPath = "falhas";
  logMensagem = "Falha na biometria (Digital nao encontrada)";
  logPendente = true;
  tipoFoto = "FALHA_BIO";
  fotoCameraPendente = true;

  server.send(200, "text/plain", "Comando de falha recebido.");
}

// --- 9. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Sistema MESTRE (Gateway Firebase) V33.2 (100% HTTP no PC) ---");

  EEPROM.begin(EEPROM_SIZE);
  carregarSenha(); 

  meuServo.attach(SERVO_PIN);
  meuServo.write(0);

  Serial.print("Conectando ao Hotspot do PC: ");
  Serial.println(WIFI_SSID);
  
  if (!WiFi.config(ipEstatico, gateway, subnet, dns)) {
    Serial.println("Falha ao configurar o IP Estático!");
  }
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nWi-Fi Conectado! IP (Fixo): ");
  Serial.println(WiFi.localIP()); // Deve ser 192.168.137.201

  // Inicia o Servidor Web
  server.on("/abrir_bio", HTTP_GET, handleAbrirBiometria);
  server.on("/falha_bio", HTTP_GET, handleFalhaBiometria);
  server.begin();
  Serial.println("Servidor HTTP (para Biometria) iniciado.");
  
  Serial.println("Inicializando Firebase...");
  config.database_url = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
  
  Serial.println("--- PRONTO ---");
}


// --- 10. LOOP ---
void loop() {
  
  server.handleClient();
  
  // Bloco 1: Lógica do Teclado
  char key = customKeypad.getKey();
  if (key) {
    
    if (key == '*') {
      Serial.println("Tentativa limpa.");
      digitado = ""; 
    }
    
    else if (key == '#') {
      Serial.print("Verificando comando digitado: ");
      Serial.println(digitado);

      // 1. Comando ABRIR
      if (digitado == SENHA_CORRETA) {
        Serial.println("SENHA CORRETA! Abrindo...");
        
        acionarServo();
        
        logPath = "aberturas";
        logMensagem = "Porta aberta pelo Teclado";
        logPendente = true;
        tipoFoto = "ABERTURA";
        fotoCameraPendente = true;
      } 
      
      // --- COMANDOS DE GESTÃO (HTTP) ---
      else if (digitado == SENHA_CORRETA + "C") {
        Serial.println("SENHA MESTRE CORRETA! Enviando comando APAGAR...");
        logEventToFirebase("gerenciamento", "Comando Apagar Tudo enviado");
        enviarComandoBio("/apagar_tudo");
      } 
      else if (digitado.startsWith(SENHA_CORRETA + "00")) {
        String idStr = digitado.substring((SENHA_CORRETA + "00").length());
        int id = idStr.toInt();
        if (id > 0 && id <= 127) {
          logEventToFirebase("gerenciamento", "Enviado comando Cadastrar ID " + idStr);
          enviarComandoBio("/cadastrar?id=" + idStr);
        } else {
          Serial.println("ID inválido.");
        }
      }
      else if (digitado.startsWith(SENHA_CORRETA + "0")) {
        String idStr = digitado.substring((SENHA_CORRETA + "0").length());
        int id = idStr.toInt();
        if (id > 0 && id <= 127) {
          logEventToFirebase("gerenciamento", "Enviado comando Excluir ID " + idStr);
          enviarComandoBio("/excluir?id=" + idStr);
        } else {
          Serial.println("ID inválido.");
        }
      }
      // --- FIM DOS COMANDOS DE GESTÃO ---

      else if (digitado.startsWith(SENHA_CORRETA + "D")) {
        Serial.println("Comando MUDAR SENHA (D) detectado.");
        String novaSenha = digitado.substring((SENHA_CORRETA + "D").length());
        
        if (novaSenha.length() > 0 && novaSenha.length() <= MAX_PASS_LEN) {
          salvarNovaSenha(novaSenha);
          logEventToFirebase("gerenciamento", "Senha Mestre alterada.");
        } else {
          Serial.println("ERRO: Nova senha inválida.");
        }
      }
      
      // FOTO POR FALHA
      else {
        Serial.println("SENHA OU COMANDO INCORRETO!");
        
        logPath = "falhas";
        logMensagem = "Senha incorreta digitada: " + digitado;
        logPendente = true;
        tipoFoto = "FALHA_SENHA";
        fotoCameraPendente = true;
      }
      
      digitado = "";
    }
    
    else {
      digitado += key;
      Serial.print("Digitado: ");
      Serial.println(digitado);
    }
  }

  // BLOCO 3: LÓGICA DO TIMER DO SERVO
  if (portaEstaAberta && (millis() - tempoPortaAberta > tempoManterPortaAberta)) {
    Serial.println("Timer do servo esgotado. Fechando a porta.");
    meuServo.write(0);
    portaEstaAberta = false;
  }

  // BLOCO 4: TIMER DO LOG (Geral)
  if (logPendente) {
    if (WiFi.status() == WL_CONNECTED && Firebase.ready()) { 
      Serial.println("Flag de log pendente detetada. Executando log...");
      logEventToFirebase(logPath, logMensagem);
      logPendente = false;
      logMensagem = "";
      logPath = "";
    }
  }

  // BLOCO 5: TIMER DA CÂMARA
  if (fotoCameraPendente) {
    if(WiFi.status() == WL_CONNECTED) {
      Serial.println("Flag da câmara pendente detetada. A executar comando HTTP...");
      enviarComandoCamera(tipoFoto);
      fotoCameraPendente = false;
      tipoFoto = "";
    }
  }
}