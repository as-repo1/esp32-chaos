#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ArduinoOTA.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_BMP085.h>
#include <DHT.h>
#include <TJpg_Decoder.h>
#include <ArduinoJson.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ============================================================
//  Pin Definitions
// ============================================================
#define TFT_CS    15
#define TFT_DC    16
#define TFT_RST   17
#define TFT_MOSI  13
#define TFT_SCLK  14

// SD Card Pins (Sharing SPI with TFT)
#define SD_CS     5
#define SD_MISO   12

// Sensor Pins
#define OLED_ADDR 0x3C
#define DHT_PIN   4
#define DHT_TYPE  DHT11
// Ultrasonic sensor removed as requested.

// Wi-Fi Config
const char* WIFI_SSID     = "Airtel_a204";
const char* WIFI_PASSWORD = "rahulkhanki";
const char* HOSTNAME      = "chaos-esp";

// BLE Config
#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// ============================================================
//  Objects & Global State
// ============================================================
Adafruit_ST7735 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP085 bmp;
WebServer server(80);
SemaphoreHandle_t dataMutex;
SemaphoreHandle_t tftMutex;

// Global State Variables
float currentTemp = 0.0;
float currentHum = 0.0;
float currentPres = 0.0;
bool bmpOk = false;
bool sdOk = false;
String bleMessage = "";
bool newBleMessage = false;

// Display mode for TFT
enum TftMode { MODE_DASHBOARD, MODE_IMAGE, MODE_BLE };
TftMode currentTftMode = MODE_DASHBOARD;
String currentImage = "";

// ============================================================
//  Helper Functions
// ============================================================
bool tft_output(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (y >= tft.height()) return 0;
  if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    tft.drawRGBBitmap(x, y, bitmap, w, h);
    xSemaphoreGive(tftMutex);
  }
  return 1;
}

void logDataToSD() {
  if (!sdOk) return;
  File logFile = SD.open("/log.csv", FILE_APPEND);
  if (logFile) {
    logFile.printf("%lu,%.2f,%.2f,%.2f\n", millis(), currentTemp, currentHum, currentPres);
    logFile.close();
  }
}

// ============================================================
//  BLE Callbacks
// ============================================================
class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String value = pCharacteristic->getValue().c_str();
      if (value.length() > 0) {
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
          bleMessage = value;
          newBleMessage = true;
          currentTftMode = MODE_BLE;
          xSemaphoreGive(dataMutex);
        }
      }
    }
};

// ============================================================
//  Web Server Handlers
// ============================================================
void handleData() {
  JsonDocument doc;
  if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    doc["temperature"] = currentTemp;
    doc["humidity"] = currentHum;
    doc["pressure"] = currentPres;
    doc["sdOk"] = sdOk;
    xSemaphoreGive(dataMutex);
  }
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleImagesList() {
  if (!sdOk) {
    server.send(500, "text/plain", "SD Card not ready");
    return;
  }
  JsonDocument doc;
  JsonArray images = doc["images"].to<JsonArray>();
  
  File root = SD.open("/");
  File file = root.openNextFile();
  while(file) {
    if(!file.isDirectory()) {
      String name = file.name();
      if (name.endsWith(".jpg") || name.endsWith(".jpeg")) {
        images.add(name);
      }
    }
    file = root.openNextFile();
  }
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleShowImage() {
  if (server.hasArg("name")) {
    String name = "/" + server.arg("name");
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      currentImage = name;
      currentTftMode = MODE_IMAGE;
      xSemaphoreGive(dataMutex);
    }
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Missing name param");
  }
}

// ============================================================
//  FreeRTOS Tasks
// ============================================================
void SensorTask(void *pvParameters) {
  for (;;) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    float p = 0.0;
    if (bmpOk) p = bmp.readPressure() / 100.0F; // hPa
    
    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
      if (!isnan(t)) currentTemp = t;
      if (!isnan(h)) currentHum = h;
      currentPres = p;
      xSemaphoreGive(dataMutex);
    }
    
    logDataToSD();
    vTaskDelay(pdMS_TO_TICKS(15000)); // 15 seconds
  }
}

void DisplayTask(void *pvParameters) {
  for (;;) {
    // 1. Update OLED with network stats
    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.println("WiFi: " + String(WiFi.status() == WL_CONNECTED ? "OK" : "NO"));
    oled.println("IP: " + WiFi.localIP().toString());
    oled.println("SD: " + String(sdOk ? "OK" : "ERR"));
    oled.println("BLE: Ready");
    oled.display();

    // 2. Update TFT based on current mode
    if (xSemaphoreTake(tftMutex, portMAX_DELAY) == pdTRUE) {
      TftMode mode;
      String msg;
      String img;
      
      if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
        mode = currentTftMode;
        msg = bleMessage;
        img = currentImage;
        newBleMessage = false; // clear flag
        xSemaphoreGive(dataMutex);
      }

      if (mode == MODE_DASHBOARD) {
        tft.fillScreen(ST77XX_BLACK);
        tft.setCursor(5, 10);
        tft.setTextColor(ST77XX_GREEN);
        tft.setTextSize(1);
        tft.println("SENSOR DASH");
        
        tft.setTextColor(ST77XX_WHITE);
        tft.setCursor(5, 30);
        tft.printf("T: %.1f C\n", currentTemp);
        tft.setCursor(5, 50);
        tft.printf("H: %.1f %%\n", currentHum);
        tft.setCursor(5, 70);
        tft.printf("P: %.1f hPa\n", currentPres);
      } 
      else if (mode == MODE_BLE) {
        tft.fillScreen(ST77XX_BLUE);
        tft.setCursor(5, 30);
        tft.setTextColor(ST77XX_WHITE);
        tft.setTextSize(2);
        tft.println("NEW MSG:");
        tft.setTextSize(1);
        tft.setCursor(5, 60);
        tft.println(msg);
        
        // Return to dashboard after 5 seconds
        vTaskDelay(pdMS_TO_TICKS(5000));
        if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
          if (currentTftMode == MODE_BLE) currentTftMode = MODE_DASHBOARD;
          xSemaphoreGive(dataMutex);
        }
      }
      else if (mode == MODE_IMAGE) {
        tft.fillScreen(ST77XX_BLACK);
        if (sdOk) {
          TJpgDec.drawSdJpg(0, 0, img.c_str());
        }
      }
      
      xSemaphoreGive(tftMutex);
    }
    
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ============================================================
//  Setup & Loop
// ============================================================
void setup() {
  Serial.begin(115200);
  dataMutex = xSemaphoreCreateMutex();
  tftMutex = xSemaphoreCreateMutex();
  
  // Custom SPI Init since pins are not standard
  SPI.begin(TFT_SCLK, SD_MISO, TFT_MOSI, -1);

  // Init TFT
  tft.initR(INITR_BLACKTAB);
  tft.fillScreen(ST77XX_BLACK);
  tft.setRotation(1);

  // Init OLED
  Wire.begin();
  if(!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED Init Failed");
  } else {
    oled.clearDisplay();
    oled.setTextColor(WHITE);
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.println("Booting...");
    oled.display();
  }

  // Init Sensors
  dht.begin();
  if (bmp.begin()) {
    bmpOk = true;
  } else {
    Serial.println("BMP085 Init Failed");
  }

  // Init SD Card
  if (!SD.begin(SD_CS, SPI)) {
    Serial.println("SD Card Mount Failed");
  } else {
    sdOk = true;
    Serial.println("SD Card Mounted");
  }

  // Init LittleFS
  if(!LittleFS.begin(true)){
    Serial.println("LittleFS Mount Failed");
  }

  // Init TJpg_Decoder
  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(true);
  TJpgDec.setCallback(tft_output);

  // Connect Wi-Fi
  WiFi.hostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected: " + WiFi.localIP().toString());

  // Init BLE
  BLEDevice::init("Chaos-ESP");
  BLEServer *pServer = BLEDevice::createServer();
  BLEService *pService = pServer->createService(SERVICE_UUID);
  BLECharacteristic *pCharacteristic = pService->createCharacteristic(
                                         CHARACTERISTIC_UUID,
                                         BLECharacteristic::PROPERTY_READ |
                                         BLECharacteristic::PROPERTY_WRITE
                                       );
  pCharacteristic->setCallbacks(new MyCallbacks());
  pService->start();
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  // Setup WebServer
  server.serveStatic("/", LittleFS, "/");
  server.on("/api/data", HTTP_GET, handleData);
  server.on("/api/images", HTTP_GET, handleImagesList);
  server.on("/api/show_image", HTTP_GET, handleShowImage);
  server.begin();

  // Setup OTA
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.begin();

  // Start FreeRTOS Tasks
  xTaskCreate(SensorTask, "SensorTask", 4096, NULL, 1, NULL);
  xTaskCreate(DisplayTask, "DisplayTask", 4096, NULL, 1, NULL);
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
  vTaskDelay(pdMS_TO_TICKS(10)); // Yield
}
