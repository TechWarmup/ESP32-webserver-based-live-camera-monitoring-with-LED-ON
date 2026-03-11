
//CREATED BY :- TECH WARMUP
// ==============================================
// ESP32-CAM + TFT + WiFi Streaming 
// ==============================================

#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <TFT_eSPI.h>

// ========== WiFi CREDENTIALS ==========
const char* ssid = "YourWiFiSSID";
const char* password = "YourWiFiPassword";

// ========== WEB SERVER ==========
WebServer server(80);

// ========== TFT SETUP ==========
TFT_eSPI tft = TFT_eSPI();
#define TFT_WIDTH  128
#define TFT_HEIGHT 160

// ========== CAMERA PINS ==========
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

// ========== VARIABLES ==========
bool cameraOK = false;
bool wifiConnected = false;
uint16_t frameBuffer[128 * 160];
uint8_t* jpgBuffer = NULL;
size_t jpgLength = 0;
unsigned long lastFrameTime = 0;
int fps = 0;
int clientCount = 0;

// ========== SETUP ==========
void setup() {
  // Disable LED
  *((volatile uint32_t*)0x3FF4400C) &= ~(1 << 4);
  
  Serial.begin(115200);
  Serial.println("\nESP32-CAM + TFT + WiFi Streaming");
  
  // Step 1: Initialize TFT
  initTFT();
  
  // Step 2: Initialize Camera (MUST BE BEFORE WiFi)
  initCamera();
  
  // Step 3: Connect to WiFi
  connectToWiFi();
  
  // Step 4: Setup Web Server
  setupWebServer();
  
  Serial.println("System Ready!");
}

// ========== TFT INITIALIZATION ==========
void initTFT() {
  Serial.println("Initializing TFT...");
  
  pinMode(15, OUTPUT);
  digitalWrite(15, HIGH);
  delay(100);
  digitalWrite(15, LOW);
  delay(100);
  digitalWrite(15, HIGH);
  delay(200);
  
  tft.init();
  tft.setRotation(2);  // Adjust as needed
  
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(20, 60);
  tft.println("ESP32-CAM");
  
  Serial.println("TFT initialized");
}

// ========== WiFi CONNECTION ==========
void connectToWiFi() {
  Serial.println("\nConnecting to WiFi...");
  
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(10, 60);
  tft.println("Connecting WiFi");
  tft.setCursor(10, 75);
  tft.println("SSID:");
  tft.setCursor(10, 85);
  tft.println(ssid);
  
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
    
    // Show WiFi connection progress on TFT
    tft.fillRect(10, 100, 108, 10, TFT_BLACK);
    tft.setCursor(10, 100);
    tft.printf("Attempt %d/30", attempts);
    
    // Blink dot
    tft.fillCircle(10 + (attempts % 4) * 10, 115, 2, attempts % 2 ? TFT_GREEN : TFT_BLACK);
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setTextSize(1);
    tft.setCursor(10, 60);
    tft.println("WiFi: CONNECTED");
    tft.setCursor(10, 75);
    tft.print("IP: ");
    tft.println(WiFi.localIP().toString());
    tft.setCursor(10, 90);
    tft.println("Stream ready!");
  } else {
    Serial.println("\nWiFi connection failed!");
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(10, 100);
    tft.println("WiFi FAILED");
  }
  
  delay(2000);
}

// ========== CAMERA INITIALIZATION ==========
void initCamera() {
  Serial.println("Initializing camera...");
  
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(20, 60);
  tft.println("CAMERA");
  tft.setTextSize(1);
  tft.setCursor(30, 90);
  tft.println("Initializing...");
  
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
  config.pixel_format = PIXFORMAT_JPEG;  // JPEG for streaming
  config.frame_size = FRAMESIZE_VGA;     // 640x480
  config.jpeg_quality = 15;              // Lower = better quality
  config.fb_count = 2;                   // Double buffer
  
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera FAILED: 0x%x\n", err);
    tft.setTextColor(TFT_RED);
    tft.setCursor(20, 120);
    tft.println("CAMERA FAILED");
    cameraOK = false;
    return;
  }
  
  Serial.println("Camera OK!");
  cameraOK = true;
  
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setCursor(30, 70);
  tft.println("CAMERA READY");
  
  delay(1000);
}

// ========== WEB SERVER SETUP ==========
void setupWebServer() {
  if (!wifiConnected) return;
  
  Serial.println("Setting up web server...");
  
  // Home page
  server.on("/", HTTP_GET, []() {
    clientCount++;
    String html = "<!DOCTYPE html><html><head>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
    html += "<title>ESP32-CAM Stream</title>";
    html += "<style>";
    html += "body { font-family: Arial; text-align: center; margin: 20px; background: #222; color: white; }";
    html += "img { max-width: 90%; height: auto; border: 2px solid #4CAF50; border-radius: 10px; }";
    html += ".button { padding: 12px 24px; margin: 10px; background: #4CAF50; color: white; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; }";
    html += ".button:hover { background: #45a049; }";
    html += ".stats { background: #333; padding: 10px; border-radius: 5px; margin: 10px; display: inline-block; }";
    html += "</style>";
    html += "</head><body>";
    html += "<h1>ESP32-CAM Live Stream</h1>";
    html += "<div class='stats'>";
    html += "<p>IP: " + WiFi.localIP().toString() + "</p>";
    html += "<p>FPS: <span id='fps'>0</span> | Clients: <span id='clients'>1</span></p>";
    html += "</div>";
    html += "<br>";
    html += "<img src='/stream' id='stream' />";
    html += "<br><br>";
    html += "<button class='button' onclick=\"location.href='/stream'\">Refresh Stream</button>";
    html += "<button class='button' onclick=\"location.href='/snapshot'\">Take Snapshot</button>";
    html += "<button class='button' onclick=\"location.href='/control'\">Camera Control</button>";
    html += "<script>";
    html += "var img = document.getElementById('stream');";
    html += "var fpsElem = document.getElementById('fps');";
    html += "var clientsElem = document.getElementById('clients');";
    html += "function refreshStream() {";
    html += "  img.src = '/stream?' + new Date().getTime();";
    html += "  setTimeout(refreshStream, 50);";  // ~20 FPS
    html += "}";
    html += "function updateStats() {";
    html += "  fetch('/stats').then(r => r.text()).then(data => {";
    html += "    var stats = data.split(',');";
    html += "    fpsElem.textContent = stats[0];";
    html += "    clientsElem.textContent = stats[1];";
    html += "  });";
    html += "  setTimeout(updateStats, 1000);";
    html += "}";
    html += "refreshStream();";
    html += "updateStats();";
    html += "</script>";
    html += "</body></html>";
    server.send(200, "text/html", html);
  });
  
  // Video stream
  server.on("/stream", HTTP_GET, []() {
    WiFiClient client = server.client();
    
    String response = "HTTP/1.1 200 OK\r\n";
    response += "Content-Type: image/jpeg\r\n";
    response += "Cache-Control: no-cache\r\n";
    response += "Connection: close\r\n\r\n";
    
    client.print(response);
    
    // Get one frame and send it
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) {
      client.write(fb->buf, fb->len);
      esp_camera_fb_return(fb);
    }
    
    client.stop();
  });
  
  // MJPEG Stream (for better streaming)
  server.on("/mjpeg", HTTP_GET, []() {
    WiFiClient client = server.client();
    
    String response = "HTTP/1.1 200 OK\r\n";
    response += "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
    client.print(response);
    
    while (client.connected()) {
      camera_fb_t *fb = esp_camera_fb_get();
      if (!fb) break;
      
      response = "--frame\r\n";
      response += "Content-Type: image/jpeg\r\n\r\n";
      client.print(response);
      client.write(fb->buf, fb->len);
      client.print("\r\n");
      
      esp_camera_fb_return(fb);
      delay(50);  // ~20 FPS
    }
    
    client.stop();
  });
  
  // Snapshot
  server.on("/snapshot", HTTP_GET, []() {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
      server.send(500, "text/plain", "Camera capture failed");
      return;
    }
    
    server.send_P(200, "image/jpeg", (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
  });
  
  // Stats
  server.on("/stats", HTTP_GET, []() {
    String stats = String(fps) + "," + String(clientCount);
    server.send(200, "text/plain", stats);
  });
  
  // Start server
  server.begin();
  Serial.println("Web server started!");
  Serial.print("Stream URL: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/");
  Serial.print("MJPEG Stream: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/mjpeg");
  
  // Display IP on TFT
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(0, 10);
  tft.println("WiFi Streaming");
  tft.setCursor(0, 25);
  tft.print("IP: ");
  tft.println(WiFi.localIP().toString());
  tft.setCursor(0, 40);
  tft.println("Stream ready!");
  tft.setCursor(0, 55);
  tft.println("/ - Web Interface");
  tft.setCursor(0, 70);
  tft.println("/mjpeg - MJPEG");
  
  delay(3000);
}

// ========== DISPLAY TEST PATTERN ON TFT ==========
void displayTestPattern() {
  static int pattern = 0;
  pattern = (pattern + 1) % 4;
  
  switch(pattern) {
    case 0:  // Color bars
      for(int y = 0; y < TFT_HEIGHT; y++) {
        for(int x = 0; x < TFT_WIDTH; x++) {
          uint16_t color;
          if(x < TFT_WIDTH/3) color = TFT_RED;
          else if(x < 2*TFT_WIDTH/3) color = TFT_GREEN;
          else color = TFT_BLUE;
          frameBuffer[y * TFT_WIDTH + x] = color;
        }
      }
      break;
      
    case 1:  // Gradient
      for(int y = 0; y < TFT_HEIGHT; y++) {
        for(int x = 0; x < TFT_WIDTH; x++) {
          uint8_t r = (x * 31) / TFT_WIDTH;
          uint8_t g = (y * 63) / TFT_HEIGHT;
          uint8_t b = ((x + y) * 31) / (TFT_WIDTH + TFT_HEIGHT);
          frameBuffer[y * TFT_WIDTH + x] = (r << 11) | (g << 5) | b;
        }
      }
      break;
      
    case 2:  // Checkerboard
      for(int y = 0; y < TFT_HEIGHT; y++) {
        for(int x = 0; x < TFT_WIDTH; x++) {
          frameBuffer[y * TFT_WIDTH + x] = ((x/16 + y/16) % 2) ? TFT_WHITE : TFT_BLACK;
        }
      }
      break;
      
    case 3:  // Moving dot
      static int dotX = 0, dotY = 0;
      dotX = (dotX + 5) % TFT_WIDTH;
      dotY = (dotY + 3) % TFT_HEIGHT;
      
      // Clear background
      for(int i = 0; i < TFT_WIDTH * TFT_HEIGHT; i++) {
        frameBuffer[i] = TFT_BLACK;
      }
      
      // Draw dot
      for(int dy = -2; dy <= 2; dy++) {
        for(int dx = -2; dx <= 2; dx++) {
          int px = dotX + dx;
          int py = dotY + dy;
          if(px >= 0 && px < TFT_WIDTH && py >= 0 && py < TFT_HEIGHT) {
            frameBuffer[py * TFT_WIDTH + px] = TFT_YELLOW;
          }
        }
      }
      break;
  }
  
  // Display on TFT
  tft.startWrite();
  tft.setAddrWindow(0, 0, TFT_WIDTH, TFT_HEIGHT);
  tft.pushPixels(frameBuffer, TFT_WIDTH * TFT_HEIGHT);
  tft.endWrite();
}

// ========== DISPLAY STATUS ON TFT ==========
void displayStatus() {
  static unsigned long lastStatusUpdate = 0;
  static int frameCounter = 0;
  static unsigned long lastFPStime = 0;
  
  frameCounter++;
  
  // Update FPS every second
  if(millis() - lastFPStime >= 1000) {
    fps = frameCounter;
    frameCounter = 0;
    lastFPStime = millis();
  }
  
  // Update status display every 100ms
  if(millis() - lastStatusUpdate >= 100) {
    // Clear status area (top 20 pixels)
    tft.fillRect(0, 0, TFT_WIDTH, 20, TFT_BLACK);
    
    // Display WiFi status
    tft.setTextColor(wifiConnected ? TFT_GREEN : TFT_RED, TFT_BLACK);
    tft.setTextSize(1);
    tft.setCursor(0, 0);
    tft.print(wifiConnected ? "WiFi:ON" : "WiFi:OFF");
    
    // Display FPS
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setCursor(60, 0);
    tft.printf("FPS:%2d", fps);
    
    // Display client count
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setCursor(100, 0);
    tft.printf("C:%d", clientCount);
    
    // Display time
    tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
    tft.setCursor(0, 10);
    tft.printf("Time:%5ds", millis() / 1000);
    
    // Display memory
    tft.setCursor(70, 10);
    tft.printf("Mem:%dK", esp_get_free_heap_size() / 1024);
    
    lastStatusUpdate = millis();
  }
}

// ========== MAIN LOOP ==========
void loop() {
  // Handle web client requests
  if(wifiConnected) {
    server.handleClient();
  }
  
  if(!cameraOK) {
    static bool blink = false;
    tft.fillScreen(blink ? TFT_RED : TFT_BLACK);
    tft.setTextColor(TFT_WHITE);
    tft.setTextSize(2);
    tft.setCursor(10, 60);
    tft.println("NO CAMERA");
    blink = !blink;
    delay(500);
    return;
  }
  
  // Display test pattern on TFT (since we can't get RGB from JPEG)
  displayTestPattern();
  
  // Update status display
  displayStatus();
  
  // Reduce client count if no recent connections
  static unsigned long lastClientCheck = 0;
  if(millis() - lastClientCheck > 10000) {  // Every 10 seconds
    clientCount = max(0, clientCount - 1);
    lastClientCheck = millis();
  }
  
  // Small delay
  delay(50);
}
