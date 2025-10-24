// ESP32-CAM TCP JPEG streamer (optimized for low lag)
#include "esp_camera.h"
#include <WiFi.h>

#define CAMERA_MODEL_AI_THINKER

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

const char* ssid = "Padhlo Gadho";
const char* password = "random1234";
const uint16_t PORT = 8000;

WiFiServer server(PORT);

void startCameraServer() {
  server.begin();
}

void setup() {
  Serial.begin(115200);

  // Camera init
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // ⚡ Optimized for speed
  config.frame_size = FRAMESIZE_QVGA; // 320x240
  config.jpeg_quality = 25;           // 0-63 (lower = better quality)
  config.fb_count = 1;                // single framebuffer
  config.grab_mode = CAMERA_GRAB_LATEST; // always get latest frame

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println("Camera init failed!");
    while (1) delay(1000);
  }

  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  uint8_t cnt = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (++cnt > 40) { Serial.println("\nFailed to connect"); break; }
  }
  Serial.println();
  Serial.print("Connected. IP: ");
  Serial.println(WiFi.localIP());

  startCameraServer();
  Serial.printf("TCP server listening on port %u\n", PORT);
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    Serial.println("Client connected");
    client.setNoDelay(true);

    while (client.connected()) {
      camera_fb_t * fb = esp_camera_fb_get();
      if (!fb) { delay(10); continue; }

      uint32_t len = fb->len;
      uint8_t header[4] = {
        (uint8_t)(len >> 24),
        (uint8_t)(len >> 16),
        (uint8_t)(len >> 8),
        (uint8_t)(len)
      };

      if (!client.write(header, 4)) { esp_camera_fb_return(fb); break; }

      size_t written = 0;
      const uint8_t* buf = fb->buf;
      while (written < len) {
        size_t toWrite = min((size_t)512, (size_t)(len - written)); // smaller chunks
        int w = client.write(buf + written, toWrite);
        if (w <= 0) break;
        written += w;
      }

      esp_camera_fb_return(fb);
      delay(33); // ~30 FPS cap
    }

    Serial.println("Client disconnected");
    client.stop();
  }

  delay(1);
}
