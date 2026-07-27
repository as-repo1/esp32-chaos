#ifndef GAME_ENGINE_H
#define GAME_ENGINE_H

#include <Arduino.h>
#include "input_manager.h"
#include "display_tft.h"
#include "display_oled.h"

enum EngineState {
    STATE_MENU,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAME_OVER
};

class Game {
public:
    virtual void init() = 0;
    virtual void update(InputState input) = 0;
    virtual void render() = 0;
    virtual void renderHUD() = 0;
    virtual bool isGameOver() = 0;
    virtual long getScore() = 0;
    virtual const char* getTitle() = 0;
    virtual ~Game() {}
};

class ChaosGameEngine {
private:
    EngineState state = STATE_MENU;
    Game* activeGame = nullptr;
    int selectedGameIndex = 0;
    const int NUM_GAMES = 2; // Starting with Tetris and Dino

    unsigned long lastGameTick = 0;
    unsigned long lastHudTick = 0;

public:
    void begin() {
        state = STATE_MENU;
        oledDisplay.renderMenuHUD("TETRIS", 0);
        renderMenu();
    }

    void setActiveGame(Game* game) {
        if (activeGame) delete activeGame;
        activeGame = game;
        activeGame->init();
        state = STATE_PLAYING;
    }

    void update(InputState input) {
        unsigned long currentMs = millis();

        if (state == STATE_MENU) {
            if (input == INPUT_LEFT_PRESSED) {
                selectedGameIndex = (selectedGameIndex - 1 + NUM_GAMES) % NUM_GAMES;
                updateMenuHUD();
                renderMenu();
            } else if (input == INPUT_RIGHT_PRESSED) {
                selectedGameIndex = (selectedGameIndex + 1) % NUM_GAMES;
                updateMenuHUD();
                renderMenu();
            } else if (input == INPUT_COMBO_PRESSED) {
                // Launch selected game (Implementation deferred to main.cpp or factory)
            }
        } 
        else if (state == STATE_PLAYING) {
            if (input == INPUT_COMBO_PRESSED) {
                state = STATE_PAUSED;
                tftDisplay.drawTextCentered(70, "PAUSED", COLOR_YELLOW, 2);
            } else {
                if (currentMs - lastGameTick >= GAME_TICK_MS) {
                    lastGameTick = currentMs;
                    activeGame->update(input);
                    activeGame->render();

                    if (activeGame->isGameOver()) {
                        state = STATE_GAME_OVER;
                        tftDisplay.drawTextCentered(70, "GAME OVER", COLOR_RED, 2);
                    }
                }
                if (currentMs - lastHudTick >= HUD_TICK_MS) {
                    lastHudTick = currentMs;
                    activeGame->renderHUD();
                }
            }
        }
        else if (state == STATE_PAUSED) {
            if (input == INPUT_COMBO_PRESSED) {
                state = STATE_PLAYING;
            } else if (input == INPUT_LEFT_HELD) {
                state = STATE_MENU; // Quit game
                begin();
            }
        }
        else if (state == STATE_GAME_OVER) {
            if (input != INPUT_NONE) {
                state = STATE_MENU;
                begin();
            }
        }
    }
    
    EngineState getState() { return state; }
    int getSelectedGameIndex() { return selectedGameIndex; }

private:
    void updateMenuHUD() {
        const char* titles[] = {"TETRIS", "DINO RUN"};
        oledDisplay.renderMenuHUD(titles[selectedGameIndex], 0); // Need wifi integration later
    }

    void renderMenu() {
        tftDisplay.clear();
        tftDisplay.drawTextCentered(20, "CHAOS ARCADE", COLOR_CYAN, 1);
        
        const char* titles[] = {"TETRIS", "DINO RUN"};
        for (int i = 0; i < NUM_GAMES; i++) {
            uint16_t color = (i == selectedGameIndex) ? COLOR_GREEN : COLOR_GRAY;
            tftDisplay.drawTextCentered(60 + (i * 20), titles[i], color, (i == selectedGameIndex) ? 2 : 1);
        }
    }
};

extern ChaosGameEngine gameEngine;

#endif // GAME_ENGINE_H
