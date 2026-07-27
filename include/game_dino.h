#ifndef GAME_DINO_H
#define GAME_DINO_H

#include "game_engine.h"
#include "sensors.h"
#include "sprites.h" // Normally we'd use PROGMEM sprites here, simplified for MVP

class GameDino : public Game {
private:
    int dinoY = 100; // Ground level
    int dinoVelY = 0;
    bool isJumping = false;
    bool isDucking = false;
    
    int cactusX = 140;
    int cactusType = 0; // 0=small, 1=tall, 2=birds
    
    long score = 0;
    int level = 1; // Speed multiplier
    bool gameOver = false;
    
    float speed = 3.0f;
    float currentCactusX = 140.0f;

public:
    void init() override {
        score = 0;
        level = 1;
        speed = 3.0f;
        dinoY = 100;
        dinoVelY = 0;
        isJumping = false;
        isDucking = false;
        gameOver = false;
        
        currentCactusX = 140.0f;
        spawnObstacle();
        
        tftDisplay.clear();
        drawBackground();
    }

    void update(InputState input) override {
        if (gameOver) return;

        // Controls
        if ((input == INPUT_RIGHT_PRESSED || input == INPUT_RIGHT_HELD) && !isJumping) {
            isJumping = true;
            dinoVelY = -12; // Jump force
            isDucking = false;
        }
        
        if (input == INPUT_LEFT_PRESSED || input == INPUT_LEFT_HELD) {
            if (!isJumping) {
                isDucking = true;
            } else {
                dinoVelY += 2; // Fast fall if duck pressed while in air
            }
        } else {
            isDucking = false;
        }

        // Physics
        if (isJumping) {
            dinoY += dinoVelY;
            dinoVelY += 1; // Gravity
            if (dinoY >= 100) {
                dinoY = 100;
                isJumping = false;
                dinoVelY = 0;
            }
        }

        // Obstacle movement
        currentCactusX -= speed;
        if (currentCactusX < -20) {
            spawnObstacle();
            score += 10;
            if (score % 100 == 0) {
                level++;
                speed += 0.5f;
            }
        }
        cactusX = (int)currentCactusX;

        // Collision logic
        int dX = 20;
        int dW = 16;
        int dH = isDucking ? 10 : 20;
        int dY = dinoY - dH;
        
        int cX = cactusX;
        int cY = 100 - (cactusType == 1 ? 24 : 16); // Base Y is 100 minus height
        int cW = 12;
        int cH = cactusType == 1 ? 24 : 16;
        
        if (cactusType == 2) { // Bird
            cY = 60; // Flying height
            cH = 10;
        }

        if (rectIntersect(dX, dY, dW, dH, cX, cY, cW, cH)) {
            gameOver = true;
        }

        // Draw everything
        renderFrame(dX, dY, dW, dH, cX, cY, cW, cH);
    }

    void render() override {}

    void renderHUD() override {
        oledDisplay.renderHUD("DINO RUN", score, level);
    }

    bool isGameOver() override { return gameOver; }
    long getScore() override { return score; }
    const char* getTitle() override { return "DINO RUN"; }

private:
    void spawnObstacle() {
        currentCactusX = TFT_WIDTH + random(10, 50);
        cactusType = random(0, 3);
    }

    bool rectIntersect(int x1, int y1, int w1, int h1, int x2, int y2, int w2, int h2) {
        return (x1 < x2 + w2 && x1 + w1 > x2 && y1 < y2 + h2 && h1 + y1 > y2);
    }

    void drawBackground() {
        Adafruit_ST7735& tft = tftDisplay.get();
        tft.drawLine(0, 100, TFT_WIDTH, 100, COLOR_WHITE); // Ground
        
        // Easter egg
        if (sensorManager.isHeatWave()) {
            tft.fillCircle(100, 20, 10, COLOR_RED); // Angry sun
        }
    }

    void renderFrame(int dX, int dY, int dW, int dH, int cX, int cY, int cW, int cH) {
        Adafruit_ST7735& tft = tftDisplay.get();
        
        // Erase old area (hacky but works for MVP without double buffering)
        tft.fillRect(0, 40, TFT_WIDTH, 60, COLOR_BLACK); 
        
        // Draw Dino
        tft.fillRect(dX, dY, dW, dH, COLOR_GREEN);
        
        // Draw Obstacle
        uint16_t cColor = (cactusType == 2) ? COLOR_CYAN : COLOR_YELLOW;
        tft.fillRect(cX, cY, cW, cH, cColor);
    }
};

#endif // GAME_DINO_H
