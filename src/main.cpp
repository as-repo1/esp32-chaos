/*
 * NanoDeck — main.cpp
 * Dual-core ESP32 firmware entry point
 * Core 0: WiFi, HTTP fetching, async web server, OTA
 * Core 1: Display (TFT + OLED), sensor reads, button handling, FreeRTOS UI tasks
 */
#include <Arduino.h>
#include <SPIFFS.h>
#include <WiFi.h>

#include "../include/config.h"
#include "system/boot_screen.h"
#include "input/mech_switch.h"
#include "sensors/bmp_sensor.h"
#include "sensors/dht_sensor.h"
#include "sensors/zambretti.h"
#include "storage/config_store.h"
#include "storage/weather_log.h"
#include "display/tft_engine.h"
#include "display/oled_engine.h"
#include "net/wifi_manager.h"
#include "net/http_client.h"
#include "net/web_server.h"
#include "system/ota.h"
#include "ui/app_drawer.h"
#include "ui/home_screen.h"
#include "ui/quick_settings.h"
#include "ui/toast.h"
#include "apps/app_clock.h"
#include "apps/app_weather.h"
#include "apps/app_graph.h"
#include "apps/app_pomodoro.h"
#include "apps/app_tasks.h"
#include "apps/app_sysstat.h"
#include "apps/app_docker.h"
#include "apps/app_network.h"
#include "apps/app_media.h"
#include "apps/app_macros.h"
#include "apps/app_alarm.h"
#include "apps/app_quotes.h"

// ── Global state definitions ─────────────────────────────────────────────────
SensorData         g_sensor;
SystemStats        g_sysstat;
MediaInfo          g_media;
NetStats           g_net;
DockerContainer    g_docker[8];
uint8_t            g_dockerCount = 0;
AppConfig          g_cfg;
volatile ThemeId   g_activeTheme = THEME_CYBERPUNK;

SemaphoreHandle_t  g_sensorMtx = nullptr;
SemaphoreHandle_t  g_netMtx    = nullptr;
SemaphoreHandle_t  g_cfgMtx    = nullptr;
QueueHandle_t      g_btnQueue  = nullptr;

// ── App registry ─────────────────────────────────────────────────────────────
AppClock       appClock;
AppWeather     appWeather;
AppGraph       appGraph;
AppPomodoro    appPomodoro;
AppTasks       appTasks;
AppSysstat     appSysstat;
AppDocker      appDocker;
AppNetwork     appNetwork;
AppMedia       appMedia;
AppMacros      appMacros;
AppAlarm       appAlarm;
AppQuotes      appQuotes;

AppBase* g_apps[] = {
    &appClock, &appWeather, &appGraph, &appPomodoro,
    &appTasks, &appSysstat, &appDocker, &appNetwork,
    &appMedia, &appMacros, &appAlarm, &appQuotes
};
constexpr uint8_t APP_COUNT = sizeof(g_apps) / sizeof(g_apps[0]);

// Navigation state
enum class NavState : uint8_t {
    HOME, DRAWER, IN_APP, QUICK_SETTINGS
};
volatile NavState  g_navState     = NavState::HOME;
volatile int8_t    g_currentApp   = 0;

// ── Helpers ───────────────────────────────────────────────────────────────────
static void navigateTo(NavState s, int8_t appIdx = -1) {
    if (appIdx >= 0) {
        g_apps[g_currentApp]->onExit();
        g_currentApp = appIdx;
        g_apps[g_currentApp]->onEnter();
    }
    g_navState = s;
}

// ── Core 0 Task: Network (WiFi data fetching + web server) ───────────────────
static void taskNetwork(void* /*param*/) {
    WiFiManager::begin();
    if (WiFiManager::connected()) {
        configTime(g_cfg.tzOffsetH * 3600 + g_cfg.tzOffsetM * 60, 0, g_cfg.ntpServer);
    }
    WebServer::begin();

    uint32_t lastFetch = 0;
    for (;;) {
        WiFiManager::maintain();
        WebServer::loop();
        OTA::handle();

        uint32_t now = millis();
        if (now - lastFetch >= NET_FETCH_INTERVAL_MS) {
            lastFetch = now;
            if (WiFiManager::connected()) {
                HttpClient::fetchSysStats();
                HttpClient::fetchMediaInfo();
                HttpClient::fetchDockerStatus();
                HttpClient::fetchNetStats();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ── Core 1 Task: Sensor reads ────────────────────────────────────────────────
static void taskSensors(void* /*param*/) {
    BmpSensor::begin();
    DhtSensor::begin();

    uint32_t lastRead = 0;
    uint32_t lastLog  = 0;
    for (;;) {
        uint32_t now = millis();
        if (now - lastRead >= SENSOR_READ_INTERVAL_MS) {
            lastRead = now;
            SensorData s;
            DhtSensor::read(s.temperature, s.humidity);
            BmpSensor::read(s.pressure, s.altitude);
            s.zambretti = Zambretti::calculate(s.pressure, s.trend);
            s.trend      = Zambretti::trend();
            s.updatedAt  = now;
            s.valid      = true;

            if (xSemaphoreTake(g_sensorMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
                g_sensor = s;
                xSemaphoreGive(g_sensorMtx);
            }
        }
        // Log weather at interval
        if (now - lastLog >= WEATHER_LOG_INTERVAL_MS) {
            lastLog = now;
            WeatherLog::push(g_sensor.temperature, g_sensor.humidity, g_sensor.pressure);
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

// ── Core 1 Task: Display + UI (runs at ~20 fps) ──────────────────────────────
static void taskDisplay(void* /*param*/) {
    TftEngine::begin();
    OledEngine::begin();
    BootScreen::show();

    HomeScreen::init();
    AppDrawer::init(g_apps, APP_COUNT);

    for (;;) {
        uint32_t frameStart = millis();

        // Process all pending button events
        ButtonEvent ev;
        while (xQueueReceive(g_btnQueue, &ev, 0) == pdTRUE) {
            // Global: both-button = Quick Settings
            if (ev.type == ButtonEvent::BOTH) {
                if (g_navState != NavState::QUICK_SETTINGS) {
                    g_navState = NavState::QUICK_SETTINGS;
                } else {
                    g_navState = NavState::HOME;
                }
                continue;
            }
            // Global: right-long = App Drawer
            if (ev.type == ButtonEvent::RIGHT_LONG) {
                if (g_navState != NavState::DRAWER) {
                    g_navState = NavState::DRAWER;
                    AppDrawer::reset();
                } else {
                    g_navState = NavState::HOME;
                }
                continue;
            }

            // State-specific routing
            switch (g_navState) {
                case NavState::HOME:
                    HomeScreen::onButton(ev);
                    break;
                case NavState::DRAWER: {
                    int8_t sel = AppDrawer::onButton(ev);
                    if (sel >= 0) navigateTo(NavState::IN_APP, sel);
                    break;
                }
                case NavState::IN_APP:
                    if (ev.type == ButtonEvent::LEFT_SINGLE)
                        g_apps[g_currentApp]->onButtonLeft(false);
                    else if (ev.type == ButtonEvent::LEFT_DOUBLE)
                        g_apps[g_currentApp]->onButtonLeft(true);
                    else if (ev.type == ButtonEvent::RIGHT_SINGLE)
                        g_apps[g_currentApp]->onButtonRight(false);
                    break;
                case NavState::QUICK_SETTINGS:
                    QuickSettings::onButton(ev);
                    break;
            }
        }

        // Render TFT
        switch (g_navState) {
            case NavState::HOME:           HomeScreen::render();         break;
            case NavState::DRAWER:         AppDrawer::render();          break;
            case NavState::IN_APP:         g_apps[g_currentApp]->renderTFT(TftEngine::tft()); break;
            case NavState::QUICK_SETTINGS: QuickSettings::render();      break;
        }
        Toast::render(TftEngine::tft());

        // Render OLED (always-on status bar + context hints)
        OledEngine::renderStatusBar();
        if (g_navState == NavState::IN_APP)
            g_apps[g_currentApp]->renderOLED(OledEngine::display());

        // Cap to ~20 fps
        uint32_t elapsed = millis() - frameStart;
        if (elapsed < DISPLAY_REFRESH_MS)
            vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS - elapsed));
    }
}

// ── Core 1 Task: Button input ────────────────────────────────────────────────
static void taskInput(void* /*param*/) {
    MechSwitch::begin();
    for (;;) {
        MechSwitch::update();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// ── setup() / loop() — runs on Core 1 ────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("\n[NanoDeck] boot");

    // SPIFFS
    if (!SPIFFS.begin(true)) {
        Serial.println("[SPIFFS] mount failed — formatting");
        SPIFFS.format();
        SPIFFS.begin(true);
    }

    // Load config
    ConfigStore::load(g_cfg);

    // Mutexes / queues
    g_sensorMtx = xSemaphoreCreateMutex();
    g_netMtx    = xSemaphoreCreateMutex();
    g_cfgMtx    = xSemaphoreCreateMutex();
    g_btnQueue  = xQueueCreate(16, sizeof(ButtonEvent));

    g_activeTheme = g_cfg.theme;

    // ── Core 0: network task
    xTaskCreatePinnedToCore(taskNetwork, "net",   8192, nullptr, TASK_PRIO_NET, nullptr, CORE_NET);

    // ── Core 1: display + sensor + input tasks
    xTaskCreatePinnedToCore(taskSensors, "sens",  4096, nullptr, TASK_PRIO_SENSOR, nullptr, CORE_DISPLAY);
    xTaskCreatePinnedToCore(taskDisplay, "disp",  8192, nullptr, TASK_PRIO_DISPLAY, nullptr, CORE_DISPLAY);
    xTaskCreatePinnedToCore(taskInput,   "input", 2048, nullptr, TASK_PRIO_INPUT, nullptr, CORE_DISPLAY);

    Serial.println("[NanoDeck] all tasks started");
}

void loop() {
    // All work is in FreeRTOS tasks — loop is idle
    vTaskDelay(pdMS_TO_TICKS(1000));
}
