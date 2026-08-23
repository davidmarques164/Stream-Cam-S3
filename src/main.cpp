#include <WiFi.h>
#include <WiFiManager.h>
#include "esp_camera.h"
#include "camera_pins.h"

WiFiServer server(80);

// Inicializa a câmera com resolução e qualidade JPEG
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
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
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_SVGA; // 800x600 - reduza se travar
    config.jpeg_quality = 12;           // 0-63, menor = melhor qualidade
    config.fb_count = 2;
    config.fb_location = CAMERA_FB_IN_PSRAM;
  } else {
    Serial.println("PSRAM nao encontrada! Reduzindo resolucao.");
    config.frame_size = FRAMESIZE_QVGA; // 320x240
    config.jpeg_quality = 15;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Falha ao iniciar camera: 0x%x\n", err);
    return false;
  }
  return true;
}

// Envia um frame JPEG como parte do stream multipart
void sendFrame(WiFiClient& client, camera_fb_t* fb) {
  client.println("--frame");
  client.println("Content-Type: image/jpeg");
  client.printf("Content-Length: %u\r\n\r\n", fb->len);
  client.write(fb->buf, fb->len);
  client.println();
}

// Lida com uma conexão HTTP: le a requisicao e serve o stream
void handleClient(WiFiClient& client) {
  // Descarta os headers da requisicao HTTP recebida
  while (client.connected() && client.available()) {
    client.readStringUntil('\n');
  }

  // Envia o cabecalho HTTP do multipart stream (MJPEG)
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
  client.println("Access-Control-Allow-Origin: *");
  client.println();

  Serial.println("Cliente conectado, iniciando stream...");

  while (client.connected()) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Falha ao capturar frame");
      continue;
    }
    sendFrame(client, fb);
    esp_camera_fb_return(fb);

    if (!client.connected()) break;
  }

  Serial.println("Cliente desconectado");
}

void setup() {
  Serial.begin(115200);
  Serial.println();

  if (!initCamera()) {
    Serial.println("Camera falhou. Reiniciando em 5s...");
    delay(5000);
    ESP.restart();
  }

  // WiFiManager: tenta conectar em uma rede salva. Se nao conseguir,
  // cria um Access Point proprio chamado "ESP32-S3-CAM" para voce
  // configurar o WiFi pelo celular ou PC.
  WiFiManager wm;

  // Descomente a linha abaixo se quiser apagar credenciais salvas para testes:
  // wm.resetSettings();

  wm.setConfigPortalTimeout(180); // portal fica ativo por 180s antes de desistir

  bool conectado = wm.autoConnect("ESP32-S3-CAM"); // nome do AP de configuracao

  if (!conectado) {
    Serial.println("Falha ao conectar. Reiniciando...");
    delay(3000);
    ESP.restart();
  }

  Serial.print("Conectado! Acesse o stream em: http://");
  Serial.println(WiFi.localIP());

  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    handleClient(client);
    client.stop();
  }
}