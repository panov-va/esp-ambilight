#include <Arduino.h>
#include <GyverHub.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_camera.h>

#include <GyverHubSettings.h>
#include "calib/CalibRoutes.h"
#include "calib/CalibState.h"

// AI Thinker ESP32-CAM pins
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

constexpr char CAM_DEVICE_NAME[] = "ESP32-CAM";
constexpr char CAM_DEVICE_ICON[] = "f03d";
constexpr char CAM_GREETING[] = "Hello from ESP32-CAM";
constexpr char CAM_FRAME_PATH[] = "/frame.jpg";
constexpr char CAM_AP_SSID[] = "ESP32-CAM-Hub";
constexpr char CAM_AP_PASS[] = "12345678";

constexpr uint32_t CAM_WIFI_TIMEOUT_MS = 15000;
constexpr uint16_t CAM_HTTP_PORT = 81;
constexpr uint32_t CAM_REFRESH_MS = 700;

GyverHub hub;
WebServer camServer(CAM_HTTP_PORT);
IPAddress camIP(0, 0, 0, 0);
uint16_t camFrameWidth = 640;
uint16_t camFrameHeight = 480;
camera_fb_t* hubFetchFrame = nullptr;
char camHubImageUrl[96] = "";

calib::FrameInfo getCalibFrameInfo();
calib::CalibStore calibStore;
calib::CalibRoutes calibRoutes(camServer, calibStore, getCalibFrameInfo);

bool initCamera() {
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
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
    camFrameWidth = 640;
    camFrameHeight = 480;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 14;
    config.fb_count = 1;
    camFrameWidth = 320;
    camFrameHeight = 240;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.print("Camera init failed, code: ");
    Serial.println((int)err);
    return false;
  }
  return true;
}

calib::FrameInfo getCalibFrameInfo() {
  return calib::FrameInfo{camFrameWidth, camFrameHeight};
}

void sendJpegFrame() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    camServer.send(503, "text/plain", "Capture failed");
    return;
  }

  camServer.sendHeader("Access-Control-Allow-Origin", "*");
  camServer.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  camServer.sendHeader("Pragma", "no-cache");
  camServer.sendHeader("Expires", "-1");
  camServer.setContentLength(fb->len);
  camServer.send(200, "image/jpeg", "");
  WiFiClient client = camServer.client();
  client.write(fb->buf, fb->len);

  esp_camera_fb_return(fb);
}

void startCameraServer() {
  camServer.on("/jpg", HTTP_GET, sendJpegFrame);
  camServer.on("/jpg/", HTTP_GET, sendJpegFrame);
  calibRoutes.begin();
  camServer.on("/", HTTP_GET, []() {
    camServer.send(200, "text/plain", "ESP32-CAM: use /jpg");
  });
  camServer.onNotFound([]() {
    const String uri = camServer.uri();
    if (uri.startsWith("/jpg")) {
      sendJpegFrame();
      return;
    }
    Serial.print("CAM HTTP 404: ");
    Serial.println(uri);
    camServer.send(404, "text/plain", "Not found");
  });
  camServer.begin();
}

void updateHubImageUrl(uint32_t stamp) {
  snprintf(
      camHubImageUrl,
      sizeof(camHubImageUrl),
      "/hub/fetch?path=%s&t=%lu",
      CAM_FRAME_PATH,
      (unsigned long)stamp);
}

bool isFrameFetchPath(const String& rawPath) {
  String path = rawPath;
  int qPos = path.indexOf('?');
  if (qPos >= 0) path.remove(qPos);
  if (path.startsWith("/www/")) path.remove(0, 4);
  return path == CAM_FRAME_PATH;
}

void onHubFetch(gh::Fetcher& f) {
  String fetchPath;
  f.path.toString(fetchPath);
  if (!isFrameFetchPath(fetchPath)) return;

  if (f.start) {
    hubFetchFrame = esp_camera_fb_get();
    if (!hubFetchFrame) {
      Serial.println("Fetch frame failed");
      return;
    }
    f.fetchBytes((uint8_t*)hubFetchFrame->buf, hubFetchFrame->len);
  } else if (hubFetchFrame) {
    esp_camera_fb_return(hubFetchFrame);
    hubFetchFrame = nullptr;
  }
}

void build(gh::Builder& b) {
  b.Title(CAM_DEVICE_NAME);
  b.Label_(F("cam_hello"), CAM_GREETING).label(F("Message"));
  b.Image_(F("cam_frame"), camHubImageUrl).label(F("Camera")).size(3, 220);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("ESP32-CAM firmware started");

  WiFi.mode(WIFI_STA);
  WiFi.begin(GH_WIFI_SSID, GH_WIFI_PASS);

  uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startMs < CAM_WIFI_TIMEOUT_MS) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    camIP = WiFi.localIP();
    Serial.print("WiFi connected, IP: ");
    Serial.println(camIP);
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(CAM_AP_SSID, CAM_AP_PASS);
    camIP = WiFi.softAPIP();
    Serial.print("AP mode, IP: ");
    Serial.println(camIP);
  }

  if (!calibStore.begin()) {
    Serial.println("Calibration storage init failed, using defaults");
  }

  if (!initCamera()) {
    Serial.println("Camera is not available");
  } else {
    startCameraServer();
    Serial.println("Camera server started at /jpg");
  }

  updateHubImageUrl(0);
  hub.config(GH_NETWORK_PREFIX, CAM_DEVICE_NAME, CAM_DEVICE_ICON);
  hub.onFetch(onHubFetch);
  hub.onBuild(build);
  hub.begin();
}

void loop() {
  hub.tick();
  camServer.handleClient();

  static uint32_t tmr = 0;
  if (millis() - tmr >= CAM_REFRESH_MS) {
    tmr = millis();
    updateHubImageUrl(tmr);
    hub.update(F("cam_frame")).value(camHubImageUrl);
  }
}
