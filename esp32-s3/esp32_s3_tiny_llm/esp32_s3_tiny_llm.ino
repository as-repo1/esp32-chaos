#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_private/brownout.h"
#include "llm_engine.h"
#include "oled_streamer.h"
#include "tok512_data.h"
#include "stories260k_data.h"

// ====================================================================
// EARLY HARDWARE PROTECTION HOOK (Disable brownout resets)
// ====================================================================
__attribute__((constructor)) static void early_power_protection(void) {
  esp_brownout_disable();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
}

// ====================================================================
// HARDWARE PIN ASSIGNMENTS (ESP32-S3-DevKitC-1 N16R8)
// ====================================================================
#define I2C_SDA         8     // I2C SDA (GPIO 8)
#define I2C_SCL         6     // I2C SCL (GPIO 6)
#define BTN_PRIMARY     7     // Button 3 / Action (GPIO 7, INPUT_PULLUP)
#define BTN_SECONDARY   4     // Button 1 / Alternative (GPIO 4, INPUT_PULLUP)
#define BTN_BOOT        0     // On-board BOOT button fallback (GPIO 0)

// Choose display driver (SH1106 1.3" or SSD1306 0.96")
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, I2C_SCL, I2C_SDA);

OLEDStreamer oled(u8g2);
LLMEngine llm;

// ====================================================================
// INTERACTIVE TEXT ADVENTURE QUEST DATA
// ====================================================================
struct QuestChoice {
    const char* label;
    const char* continuation;
};

struct Quest {
    const char* category;
    const char* title;
    const char* prompt;
    QuestChoice choices[2];
};

const Quest QUESTS[] = {
    {
        "DUNGEON QUEST",
        "The Secret Cave",
        "Deep inside the cave, Lily found a glowing chest.",
        {
            { "A) Open the chest", "Lily opened the shiny chest. Inside was " },
            { "B) Walk away safe", "Lily stepped back carefully and whispered, " }
        }
    },
    {
        "SPACE ODYSSEY",
        "The Alien Starship",
        "The little robot scanned the dark starship.",
        {
            { "A) Send radio signal", "The robot sent a loud signal into the dark. " },
            { "B) Hide behind shield", "The robot hid behind the shield and waited. " }
        }
    },
    {
        "MAGIC FOREST",
        "The Talking Fox",
        "A golden fox jumped out and asked for food.",
        {
            { "A) Share sweet apple", "Timmy gave the golden fox a sweet red apple. " },
            { "B) Ask secret path",   "Timmy asked the fox to show the secret path. " }
        }
    },
    {
        "CYBER VAULT",
        "The Locked Gate",
        "The terminal screen flickered with red lights.",
        {
            { "A) Override firewall", "The hacker bypassed the firewall code. Suddenly, " },
            { "B) Pull power cable",  "The power was shut off with a loud snap. " }
        }
    },
    {
        "DRAGON'S PEAK",
        "The Sleeping Beast",
        "A big green dragon was sleeping on a pile of toys.",
        {
            { "A) Sneak past claws", "Lily tiptoed quietly past the giant claws. " },
            { "B) Offer warm cookie", "Lily put a fresh warm cookie near its nose. " }
        }
    },
    {
        "DEEP OCEAN",
        "The Sunken Temple",
        "Underwater, a tiny fish pointed to a golden door.",
        {
            { "A) Push door open",   "The golden door creaked open into a hall of light. " },
            { "B) Follow blue fish", "The fish swam quickly toward the coral reef. " }
        }
    }
};
const int NUM_QUESTS = sizeof(QUESTS) / sizeof(QUESTS[0]);

// ====================================================================
// STATE MACHINE
// ====================================================================
enum AppState {
    STATE_QUEST_SELECT,
    STATE_GENERATING,
    STATE_CHOICE_SELECT,
    STATE_FINISHED
};
AppState state = STATE_QUEST_SELECT;

int currentQuestIdx = 0;
int selectedChoice = 0;
int currentChapter = 1;
String customPrompt = "";

// Button Debounce and Press Timing
unsigned long btnPressTime = 0;
bool btnWasDown = false;
bool requestStop = false;

// Statistics
unsigned long genStartTime = 0;
int genTokenCount = 0;

bool isButtonPressed() {
    return (digitalRead(BTN_PRIMARY) == LOW) || 
           (digitalRead(BTN_SECONDARY) == LOW) || 
           (digitalRead(BTN_BOOT) == LOW);
}

// ====================================================================
// RUN INFERENCE FOR A SCENE / CHAPTER
// ====================================================================
void runChapter(const char* promptText) {
    state = STATE_GENERATING;
    requestStop = false;
    oled.clearStream();

    Serial.println("\n--- [START GENERATING CHAPTER] ---");
    Serial.printf("Prompt: \"%s\"\n\n", promptText);

    oled.appendPiece(promptText);
    Serial.print(promptText);

    genStartTime = millis();
    genTokenCount = 0;

    int totalTokens = llm.generate(
        promptText,
        110,    // max tokens per chapter
        0.8f,   // temperature
        0.9f,   // top-p
        [](const char* piece) -> bool {
            if (isButtonPressed()) {
                requestStop = true;
                return false;
            }
            Serial.print(piece);
            oled.appendPiece(piece);
            genTokenCount++;
            return true;
        }
    );

    unsigned long durationMs = millis() - genStartTime;
    if (durationMs == 0) durationMs = 1;
    float durationSec = durationMs / 1000.0f;
    float tokPerSec = (totalTokens > 0) ? (totalTokens / durationSec) : 0.0f;

    Serial.println("\n\n--- [CHAPTER COMPLETED] ---");
    Serial.printf("Generated: %d tokens in %.2fs (%.1f tokens/sec)\n\n",
                  totalTokens, durationSec, tokPerSec);

    delay(700);

    // If Chapter 1 finished, prompt the user for Decision Choice!
    if (currentChapter == 1) {
        state = STATE_CHOICE_SELECT;
        selectedChoice = 0;
        oled.showChoices(
            "WHAT WILL YOU DO?",
            QUESTS[currentQuestIdx].choices[0].label,
            QUESTS[currentQuestIdx].choices[1].label,
            selectedChoice
        );
        Serial.println("[CHOICE READY] Click button to toggle A/B, hold to choose!");
    } else {
        // Quest completed
        state = STATE_FINISHED;
        oled.showStats(totalTokens, durationSec, tokPerSec);
    }
}

// ====================================================================
// SETUP
// ====================================================================
void setup() {
    esp_brownout_disable();
    WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

    Serial.begin(115200);
    delay(300);

    Serial.println("\n\n==========================================");
    Serial.println("  ESP32-S3 Interactive AI Adventure Console");
    Serial.println("==========================================");

    pinMode(BTN_PRIMARY, INPUT_PULLUP);
    pinMode(BTN_SECONDARY, INPUT_PULLUP);
    pinMode(BTN_BOOT, INPUT_PULLUP);

    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setTimeOut(500);
    Wire.setClock(400000);
    delay(20);

    oled.begin();
    oled.showMessage("BOOTING...", "Init S3-N16R8 PSRAM");

    if (psramFound()) {
        Serial.printf("[PSRAM] Found! Total: %u KB, Free: %u KB\n",
                      ESP.getPsramSize() / 1024, ESP.getFreePsram() / 1024);
    } else {
        Serial.println("[ERROR] PSRAM NOT FOUND! Enable Tools > PSRAM > OPI PSRAM");
        oled.showMessage("PSRAM ERROR!", "Enable OPI PSRAM!");
        while (1) { delay(1000); }
    }

    oled.showMessage("LOADING MODEL", "Stories260K (1.05MB)");
    Serial.println("[LLM] Loading model into 8MB PSRAM...");

    bool loaded = llm.initFromMemory(stories260k_bin, stories260k_bin_len,
                                    tok512_bin, tok512_bin_len);

    if (loaded) {
        const Config& cfg = llm.getConfig();
        Serial.printf("[LLM] Ready! Dim=%d, Layers=%d, Heads=%d, Vocab=%d\n",
                      cfg.dim, cfg.n_layers, cfg.n_heads, cfg.vocab_size);
        Serial.printf("[PSRAM] Free PSRAM: %u KB\n", ESP.getFreePsram() / 1024);
    } else {
        Serial.println("[ERROR] Failed to load LLM weights or tokenizer!");
        oled.showMessage("LOAD ERROR!", "Model init failed");
        while (1) { delay(1000); }
    }

    state = STATE_QUEST_SELECT;
    oled.showQuestMenu(currentQuestIdx, NUM_QUESTS, 
                       QUESTS[currentQuestIdx].category, 
                       QUESTS[currentQuestIdx].title);

    Serial.println("\n[READY] Click button to cycle Quests, hold (>400ms) to Embark!");
    Serial.println("[READY] Or type a custom prompt in the Serial Monitor and press Enter!\n");
}

// ====================================================================
// MAIN LOOP
// ====================================================================
void loop() {
    // 1. Serial Monitor for custom prompts
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        if (line.length() > 0) {
            customPrompt = line;
            currentChapter = 2; // single-shot mode
            runChapter(customPrompt.c_str());
            return;
        }
    }

    // 2. Button Handling (Active LOW)
    bool btnDown = isButtonPressed();

    if (btnDown && !btnWasDown) {
        btnPressTime = millis();
        btnWasDown = true;
    } else if (!btnDown && btnWasDown) {
        unsigned long pressDuration = millis() - btnPressTime;
        btnWasDown = false;

        if (state == STATE_QUEST_SELECT) {
            if (pressDuration >= 400) {
                // Long press -> Embark on selected Quest!
                currentChapter = 1;
                runChapter(QUESTS[currentQuestIdx].prompt);
            } else {
                // Short click -> Next Quest Category
                currentQuestIdx = (currentQuestIdx + 1) % NUM_QUESTS;
                oled.showQuestMenu(currentQuestIdx, NUM_QUESTS, 
                                   QUESTS[currentQuestIdx].category, 
                                   QUESTS[currentQuestIdx].title);
            }
        } 
        else if (state == STATE_CHOICE_SELECT) {
            if (pressDuration >= 400) {
                // Long press -> Pick selected Choice!
                Serial.printf("\n[PLAYER DECIDED] Choice: %s\n", 
                              QUESTS[currentQuestIdx].choices[selectedChoice].label);
                currentChapter = 2;
                runChapter(QUESTS[currentQuestIdx].choices[selectedChoice].continuation);
            } else {
                // Short click -> Toggle between Choice A and Choice B
                selectedChoice = 1 - selectedChoice;
                oled.showChoices(
                    "WHAT WILL YOU DO?",
                    QUESTS[currentQuestIdx].choices[0].label,
                    QUESTS[currentQuestIdx].choices[1].label,
                    selectedChoice
                );
            }
        } 
        else if (state == STATE_FINISHED) {
            // Click -> Return to Quest Select Menu
            state = STATE_QUEST_SELECT;
            oled.showQuestMenu(currentQuestIdx, NUM_QUESTS, 
                               QUESTS[currentQuestIdx].category, 
                               QUESTS[currentQuestIdx].title);
        }
    }

    delay(20);
}
