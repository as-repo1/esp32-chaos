/*
 * NanoDeck — main.cpp (v2.0 Optimized)
 * High-performance dual-core ESP32 architecture
 * Core 0: Network (WiFi, Async Web Server, WebSocket, HTTP Polling, OTA)
 * Core 1: 60 FPS Sprite Double-Buffered Display, 400kHz Event OLED, Instant Input, Sensor Logging
 */
#include <Arduino.h>
#include "../include/config.h"
#include "storage/storage_manager.h"
#include "sensors/sensor_manager.h"
#include "input/input_manager.h"
#include "display/display_manager.h"
#include "net/network_manager.h"
#include "net/ble_media.h"
#include "apps/apps_system.h"
#include "apps/apps_productivity.h"
#include "apps/apps_tools.h"
#include <Wire.h>

// ── Global State Instances ───────────────────────────────────────────────────
SensorData         g_sensor;
SystemStats        g_sysstat;
MediaInfo          g_media;
NetStats           g_net;

AppConfig          g_cfg;
volatile ThemeId   g_activeTheme = THEME_CYBERPUNK;

SemaphoreHandle_t  g_sensorMtx = nullptr;
SemaphoreHandle_t  g_netMtx    = nullptr;
SemaphoreHandle_t  g_cfgMtx    = nullptr;
SemaphoreHandle_t  g_i2cMtx    = nullptr;
QueueHandle_t      g_btnQueue  = nullptr;

// ── App Registry (12 Apps) ───────────────────────────────────────────────────
static AppClock       appClock;
static AppWeather     appWeather;
static AppGraph       appGraph;
static AppNetwork     appNetwork;
static AppSysstat     appSysstat;
static AppSettings    appSettings;

static AppPomodoro    appPomodoro;
static AppTasks       appTasks;
static AppAlarm       appAlarm;

static AppMedia       appMedia;
static AppVisualizer  appVisualizer;
static AppMacros      appMacros;
static AppQuotes      appQuotes;
static AppGPIO        appGPIO;

static AppBase* g_apps[] = {
    &appClock, &appWeather, &appGraph, &appNetwork, &appSysstat, &appSettings,
    &appPomodoro, &appTasks, &appAlarm,
    &appMedia, &appVisualizer, &appMacros, &appQuotes, &appGPIO
};
static constexpr uint8_t APP_COUNT = sizeof(g_apps) / sizeof(g_apps[0]);

static volatile NavState g_navState   = NavState::HOME;
static volatile int8_t   g_currentApp = 0;

static void navigateTo(NavState s, int8_t appIdx = -1) {
    g_apps[g_currentApp]->onExit();
    if (appIdx >= 0 && appIdx < APP_COUNT) {
        g_currentApp = appIdx;
        g_apps[g_currentApp]->onEnter();
    }
    g_navState = s;
    DisplayManager::requestOledUpdate();
}

// ── Core 0: Network Task ─────────────────────────────────────────────────────
static void taskNetwork(void* /*param*/) {
    NetworkManager::begin();

    uint32_t lastFetch = 0;
    for (;;) {
        NetworkManager::loop();

        uint32_t now = millis();
        if (now - lastFetch >= NET_FETCH_INTERVAL_MS) {
            lastFetch = now;
            if (NetworkManager::isConnected()) {
                NetworkManager::fetchAll();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ── Core 1: Sensors & Alarm Task ─────────────────────────────────────────────
static void taskSensors(void* /*param*/) {
    SensorManager::begin();

    uint32_t lastRead = 0;
    uint32_t lastLog  = 0;
    SensorData s;           // persistent local copy — updated every SENSOR_READ_INTERVAL_MS
    for (;;) {
        uint32_t now = millis();

        // 1. Read Sensors into local copy, then swap into shared g_sensor under mutex
        if (now - lastRead >= SENSOR_READ_INTERVAL_MS) {
            lastRead = now;
            SensorManager::readSensors(s);
            if (xSemaphoreTake(g_sensorMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
                g_sensor = s;
                xSemaphoreGive(g_sensorMtx);
            }
        }

        // 2. Periodic Weather Log — use local s (always valid, no mutex needed)
        if (now - lastLog >= WEATHER_LOG_INTERVAL_MS) {
            lastLog = now;
            SensorManager::logWeather(s.temperature, s.humidity, s.pressure);
        }

        // 3. Alarm Trigger Check
        AppAlarm::checkAlarm();

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

// ── Core 1: High-Speed Display & UI Task (60 FPS) ────────────────────────────
static void taskDisplay(void* /*param*/) {
    DisplayManager::begin();
    DisplayManager::showBoot();

    for (;;) {
        uint32_t frameStart = millis();

        // 1. Process Button Queue
        ButtonEvent ev;
        while (xQueueReceive(g_btnQueue, &ev, 0) == pdTRUE) {
            DisplayManager::handleActivity();

            // Global: Both buttons = Back / Quick Settings toggle
            if (ev.type == ButtonEvent::BOTH) {
                if (g_navState == NavState::ABOUT_MANUAL) {
                    navigateTo(NavState::QUICK_SETTINGS);
                } else if (g_navState == NavState::IN_APP) {
                    DisplayManager::setDrawerSelection(g_currentApp);
                    navigateTo(NavState::DRAWER);
                } else if (g_navState == NavState::DRAWER) {
                    navigateTo(NavState::HOME);
                } else if (g_navState == NavState::QUICK_SETTINGS) {
                    navigateTo(NavState::HOME);
                } else {
                    navigateTo(NavState::QUICK_SETTINGS);
                }
                continue;
            }

            // Global: Right Long-Hold = In-App action (e.g. Vol+) or App Drawer toggle
            if (ev.type == ButtonEvent::RIGHT_LONG) {
                if (g_navState == NavState::IN_APP) {
                    g_apps[g_currentApp]->onButtonRight(true);
                } else if (g_navState != NavState::DRAWER) {
                    navigateTo(NavState::DRAWER);
                } else {
                    navigateTo(NavState::HOME);
                }
                continue;
            }

            // Contextual Routing
            switch (g_navState) {
                case NavState::HOME:
                    DisplayManager::onHomeButton(ev);
                    break;
                case NavState::DRAWER: {
                    int8_t chosen = DisplayManager::onDrawerButton(ev, APP_COUNT);
                    if (chosen >= 0) navigateTo(NavState::IN_APP, chosen);
                    break;
                }
                case NavState::IN_APP:
                    if (ev.type == ButtonEvent::LEFT_SINGLE) {
                        g_apps[g_currentApp]->onButtonLeft(false);
                    } else if (ev.type == ButtonEvent::LEFT_HOLD) {
                        g_apps[g_currentApp]->onButtonLeft(true);
                    } else if (ev.type == ButtonEvent::RIGHT_SINGLE) {
                        g_apps[g_currentApp]->onButtonRight(false);
                    }
                    break;
                case NavState::QUICK_SETTINGS:
                    if (DisplayManager::onQuickSettingsButton(ev) == 1) {
                        DisplayManager::resetAboutManual();
                        navigateTo(NavState::ABOUT_MANUAL);
                    }
                    break;
                case NavState::ABOUT_MANUAL:
                    DisplayManager::onAboutManualButton(ev);
                    break;
            }
        }

        // 2. Render 60 FPS Double-Buffered Frame
        DisplayManager::renderFrame(g_navState, g_apps[g_currentApp], g_currentApp, g_apps, APP_COUNT);

        // 3. Cap Frame Time (60 FPS budget = 16ms)
        uint32_t elapsed = millis() - frameStart;
        if (elapsed < DISPLAY_REFRESH_MS) {
            vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS - elapsed));
        }
    }
}

// ── Core 1: Instant Input Task (5ms Polling) ─────────────────────────────────
static void taskInput(void* /*param*/) {
    InputManager::begin();
    for (;;) {
        InputManager::update();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// ── Setup & Loop ─────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("\n[NanoDeck] booting v" NANODECK_VER " (Optimized)");

    StorageManager::begin();
    StorageManager::loadConfig(g_cfg);
    // Migrate stale server configs to current defaults
    if (g_cfg.serverPort == 8090 || g_cfg.serverPort == 8080) {
        g_cfg.serverPort = 9090;
        strlcpy(g_cfg.serverIP, "192.168.1.12", sizeof(g_cfg.serverIP));
        StorageManager::saveConfig(g_cfg);
    }
    g_activeTheme = g_cfg.theme;

    g_sensorMtx = xSemaphoreCreateMutex();
    g_netMtx    = xSemaphoreCreateMutex();
    g_cfgMtx    = xSemaphoreCreateMutex();
    g_i2cMtx    = xSemaphoreCreateMutex();
    g_btnQueue  = xQueueCreate(16, sizeof(ButtonEvent));

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);

    // Core 0: Network
    xTaskCreatePinnedToCore(taskNetwork, "net",  16384, nullptr, TASK_PRIO_NET, nullptr, CORE_NET);

    // Bluetooth BLE Media Remote
    BleMedia::begin();

    // Core 1: Sensors, Display, Input
    xTaskCreatePinnedToCore(taskSensors, "sens",  4096, nullptr, TASK_PRIO_SENSOR, nullptr, CORE_DISPLAY);
    xTaskCreatePinnedToCore(taskDisplay, "disp", 12288, nullptr, TASK_PRIO_DISPLAY, nullptr, CORE_DISPLAY);
    xTaskCreatePinnedToCore(taskInput,   "input", 2048, nullptr, TASK_PRIO_INPUT, nullptr, CORE_DISPLAY);

    Serial.println("[NanoDeck] all tasks pinned and active");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
