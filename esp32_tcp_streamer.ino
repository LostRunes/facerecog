// ESP32-CAM TCP JPEG streamer
// Put your SSID and PASS below
#include "esp_camera.h"
#include <WiFi.h>

// === CAMERA MODEL: set AI_THINKER for most ESP32-CAM MB boards ===
#define CAMERA_MODEL_AI_THINKER
//#include "camera_pins.h" // We'll define pins below if needed

// If your board doesn't have camera_pins.h, below are AI-Thinker pins (uncomment):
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

// TCP server port
const uint16_t PORT = 8000;

WiFiServer server(PORT);

void startCameraServer() {
  server.begin();
}

void setup() {
  Serial.begin(115200);
  Serial.println();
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

  // lower res for lower latency
  config.frame_size = FRAMESIZE_SVGA; // try QQVGA,QVGA,VGA,SVGA,UXGA - smaller = faster
  config.jpeg_quality = 12; // 0-63 (lower is better quality). Reduce to 10-20 for speed
  config.fb_count = 2; // 1 or 2

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    while (1) delay(1000);
  }

  // Connect WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  uint8_t cnt=0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (++cnt > 40) { Serial.println("\nFailed to connect"); break; }
  }
  Serial.println();
  Serial.print("Connected. IP: ");
  Serial.println(WiFi.localIP());

  // Start TCP server
  startCameraServer();
  Serial.printf("TCP server listening on port %u\n", PORT);
}

void loop() {
  WiFiClient client = server.available(); // check for incoming client
  if (client) {
    Serial.println("Client connected");
    client.setNoDelay(true); // disable Nagle for lower latency
    while (client.connected()) {
      camera_fb_t * fb = NULL;
      // Capture
      fb = esp_camera_fb_get();
      if (!fb) {
        Serial.println("Camera capture failed");
        delay(50);
        continue;
      }

      // Send 4-byte big-endian length then JPEG data
      uint32_t len = fb->len;
      uint8_t header[4];
      header[0] = (len >> 24) & 0xFF;
      header[1] = (len >> 16) & 0xFF;
      header[2] = (len >> 8) & 0xFF;
      header[3] = (len) & 0xFF;

      // write header
      if (!client.write(header, 4)) {
        Serial.println("Failed to send header");
        esp_camera_fb_return(fb);
        break;
      }
      // write frame
      size_t written = 0;
      const uint8_t* buf = fb->buf;
      while (written < len) {
        size_t toWrite = min((size_t)1024, (size_t)(len - written));
        int w = client.write(buf + written, toWrite);
        if (w <= 0) {
          Serial.println("Write failed during frame");
          break;
        }
        written += w;
      }
      esp_camera_fb_return(fb);

      // optional: a tiny delay to control FPS
      delay(50); // ~20 FPS. Increase for lower CPU usage or decrease for lower latency
    }
    Serial.println("Client disconnected");
    client.stop();
  }
  delay(10);
}
