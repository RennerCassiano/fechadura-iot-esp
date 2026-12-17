/*
 * CÓDIGO DO ESP 3 (ESP32-CAM) (Hotspot PC - VGA Estável)
 */

// --- Bibliotecas ---
#include "esp_camera.h"
#include "Arduino.h"
#include "FS.h"
#include "SD_MMC.h"
#include <WiFi.h>
#include <WebServer.h>
#include "time.h" 
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "secrets.h"

// --- Credenciais de Wi-Fi ---
// Credenciais carregadas via secrets.h (copie secrets.example.h para secrets.h)

// --- Configuração de NTP (Tempo) ---
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = -3 * 3600;
const int   daylightOffset_sec = 0;

// --- Configuração de IP Estático (ESP 3) ---
IPAddress ipEstatico(192, 168, 137, 200); // IP deste ESP
IPAddress gateway(192, 168, 137, 1);    // IP do PC (Gateway)
IPAddress subnet(255, 255, 255, 0); 
IPAddress dns(192, 168, 137, 1);

// --- Definições dos Pinos da Câmara ---
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

WebServer server(80);

// --- FUNÇÃO DO CARTÃO SD (Salva Foto) ---
void salvarFotoNoSD() {
  
  String prefix = "FOTO"; 
  if (server.hasArg("tipo")) {
    prefix = server.arg("tipo");
  }

  Serial.printf("Recebido comando de foto HTTP! (Tipo: %s). A capturar snapshot (640x480)...\n", prefix.c_str());

  camera_fb_t * fb = esp_camera_fb_get();  
  if (!fb) {
    Serial.println("Falha na captura da câmara!");
    server.send(500, "text/plain", "Falha na captura");
    return;
  }
  
  char timeString[40];
  struct tm timeinfo;

  if(!getLocalTime(&timeinfo)){
    Serial.println("Falha ao obter a hora! A usar 'millis()' como nome.");
    sprintf(timeString, "%s_%lu", prefix.c_str(), millis()); 
  } else {
    strftime(timeString, sizeof(timeString), (prefix + "_%d-%m-%Y_%H-%M-%S").c_str(), &timeinfo);
  }
  
  String path = "/" + String(timeString) + ".jpg";

  Serial.printf("A guardar foto em: %s\n", path.c_str());
  File file = SD_MMC.open(path.c_str(), FILE_WRITE);
  
  if (!file) {
    Serial.println("Falha ao abrir o ficheiro no cartão SD!");
    server.send(500, "text/plain", "Falha no SD");
  } else {
    file.write(fb->buf, fb->len);
    Serial.printf("Foto guardada com sucesso! Tamanho: %u bytes\n", fb->len);
    server.send(200, "text/plain", "Foto guardada com sucesso!");
  }
  
  file.close();
  esp_camera_fb_return(fb);
}

// --- Gerador da Página da Galeria ---
void handleGaleria() {
  Serial.println("A servir a Homepage (Galeria)...");
  String page = "<html><head><title>Galeria ESP32-CAM</title>";
  page += "<style>body{font-family: Arial, sans-serif; margin: 20px;}";
  page += "h1{color: #333;} a{text-decoration: none; color: #007bff;}";
  page += "a:hover{text-decoration: underline;}</style>";
  page += "</head><body>";
  
  page += "<h1>Sistema de Seguranca</h1>";
  page += "<h2>Galeria de Fotos</h2><hr>"; 
  page += "<p>Ficheiros Salvos (Fotos de Abertura e Falha):</p>";

  File root = SD_MMC.open("/");
  if(!root){
    Serial.println("Falha ao abrir o cartao SD");
    page += "Falha ao ler o cartao SD!";
  } else {
    File file = root.openNextFile();
    while(file){
      if(!file.isDirectory()){
        String fileName = file.name();
        if(fileName.endsWith(".jpg")) {
          page += "<p><a href='" + fileName + "'>" + fileName + "</a></p>";
        }
      }
      file = root.openNextFile();
    }
  }
  root.close();
  page += "<hr></body></html>";
  
  server.send(200, "text/html", page);
}

// --- Servidor de Ficheiros ---
void handleFileDownload() {
  String path = server.uri();
  Serial.print("Pedido de download para o ficheiro: ");
  Serial.println(path);

  if(path.endsWith(".jpg") && SD_MMC.exists(path)) {
    File file = SD_MMC.open(path, FILE_READ);
    server.streamFile(file, "image/jpeg");
    file.close();
  } else {
    Serial.println("Ficheiro nao encontrado.");
    server.send(404, "text/plain", "404: Ficheiro Nao Encontrado");
  }
}

// --- SETUP ---
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); 
  
  Serial.begin(115200);
  Serial.println("\n--- ESP32-CAM (HTTP Server) V3.2 (VGA Estável) ---");
  
  // --- 1. Inicializa a Câmara (MÉDIA QUALIDADE) ---
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA; // <-- (640x480)
  config.jpeg_quality = 12;
  config.fb_count = 1; 

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Falha na inicialização da câmara! Erro 0x%x", err);
    return;
  }
  Serial.println("Câmara iniciada com sucesso (Modo VGA/Média Qualidade).");


  // --- 2. Inicializa o Cartão SD ---
  if (!SD_MMC.begin()) {
    Serial.println("Falha ao montar o Cartão SD_MMC!");
    return;
  }
  Serial.println("Cartão SD_MMC montado com sucesso.");

  
  // --- 3. Inicializa o Wi-Fi (COM IP FIXO) ---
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
  Serial.print("Endereço IP (Fixo): ");
  Serial.println(WiFi.localIP()); // Deve ser 192.168.137.200
  
  // --- 4. Sincroniza a Hora ---
  Serial.println("A sincronizar a hora (NTP)...");
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  struct tm timeinfo;
  if(!getLocalTime(&timeinfo)){
    Serial.println("Falha ao obter a hora do NTP.");
  } else {
    Serial.println("Hora sincronizada com sucesso!");
    Serial.println(&timeinfo, "%d-%m-%Y %H:%M:%S");
  }

  // --- 6. Inicializa o Web Server (Porta 80) ---
  server.on("/tirar_foto", HTTP_GET, salvarFotoNoSD);
  server.on("/", HTTP_GET, handleGaleria);
  server.onNotFound(handleFileDownload);
  
  server.begin();
  Serial.println("Servidor HTTP (Galeria/Snapshot) iniciado na porta 80.");
}


// --- LOOP ---
void loop() {
  server.handleClient();
  delay(10);
}