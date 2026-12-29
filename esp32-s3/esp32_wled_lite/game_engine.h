#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include <Preferences.h>
#include "config.h"
#include "sound_fx.h"

// ====================================================================
// RETRO ARCADE MINI GAMES ENGINE (128x64 SH1106 OLED)
// 1. Retro Snake  2. Brick Breaker / Pong  3. Space Invaders  4. Flappy Pixel
// Controlled via 4 Buttons + Touch Back/Home + Sound FX & RGB Feedback
// ====================================================================

uint8_t activeGameId = 0;          // 0: Snake, 1: Pong/Bricks, 2: Invaders, 3: Flappy Pixel
uint8_t gameState = 0;             // 0: Menu, 1: Playing, 2: Game Over
uint16_t gameScore = 0;
uint16_t gameHighScore[4] = {0, 0, 0, 0};
static bool newHighScoreBanner = false;

// Forward declaration from internal_led.h
void triggerRgbFlash(uint8_t r, uint8_t g, uint8_t b, unsigned long durationMs);

// --------------------------------------------------------------------
// HIGH SCORE NVS PERSISTENCE
// --------------------------------------------------------------------
inline void loadGameScores() {
  Preferences gPrefs;
  if (gPrefs.begin("lumios_games", true)) {
    gameHighScore[0] = gPrefs.getUShort("hs_snake", 0);
    gameHighScore[1] = gPrefs.getUShort("hs_pong", 0);
    gameHighScore[2] = gPrefs.getUShort("hs_inv", 0);
    gameHighScore[3] = gPrefs.getUShort("hs_flap", 0);
    gPrefs.end();
  }
}

inline void saveGameScore(uint8_t gameIdx, uint16_t score) {
  if (gameIdx >= 4) return;
  if (score > gameHighScore[gameIdx]) {
    gameHighScore[gameIdx] = score;
    newHighScoreBanner = true;
    triggerRgbFlash(255, 200, 0, 800); // Gold flash on High Score
    soundPlaySuccess();
    Preferences gPrefs;
    if (gPrefs.begin("lumios_games", false)) {
      if (gameIdx == 0) gPrefs.putUShort("hs_snake", score);
      else if (gameIdx == 1) gPrefs.putUShort("hs_pong", score);
      else if (gameIdx == 2) gPrefs.putUShort("hs_inv", score);
      else if (gameIdx == 3) gPrefs.putUShort("hs_flap", score);
      gPrefs.end();
    }
  } else {
    newHighScoreBanner = false;
    triggerRgbFlash(255, 0, 0, 400); // Red flash on Game Over
    soundPlayBack();
  }
}

// ====================================================================
// GAME 1: RETRO SNAKE
// Grid: 32x16 cells of 4x4 pixels
// ====================================================================
#define SNAKE_MAX_LEN 64
struct Point { int8_t x, y; };
static Point snakeBody[SNAKE_MAX_LEN];
static uint8_t snakeLen = 4;
static int8_t snakeDirX = 1;
static int8_t snakeDirY = 0;
static Point snakeFood = {16, 8};
static unsigned long lastSnakeTick = 0;
static uint16_t snakeSpeedMs = 120;

inline void spawnSnakeFood() {
  snakeFood.x = random(1, 31);
  snakeFood.y = random(1, 15);
}

inline void initSnake() {
  snakeLen = 4;
  snakeDirX = 1;
  snakeDirY = 0;
  for (int i = 0; i < snakeLen; i++) {
    snakeBody[i].x = 10 - i;
    snakeBody[i].y = 8;
  }
  spawnSnakeFood();
  gameScore = 0;
  snakeSpeedMs = 120;
  lastSnakeTick = millis();
}

inline void updateSnake() {
  unsigned long now = millis();
  if (now - lastSnakeTick < snakeSpeedMs) return;
  lastSnakeTick = now;

  // Move body
  for (int i = snakeLen - 1; i > 0; i--) {
    snakeBody[i] = snakeBody[i - 1];
  }
  snakeBody[0].x += snakeDirX;
  snakeBody[0].y += snakeDirY;

  // Wall wrap-around (Classic Nokia wrap)
  if (snakeBody[0].x < 0) snakeBody[0].x = 31;
  else if (snakeBody[0].x >= 32) snakeBody[0].x = 0;
  if (snakeBody[0].y < 0) snakeBody[0].y = 15;
  else if (snakeBody[0].y >= 16) snakeBody[0].y = 0;

  // Self collision check
  for (int i = 1; i < snakeLen; i++) {
    if (snakeBody[0].x == snakeBody[i].x && snakeBody[0].y == snakeBody[i].y) {
      gameState = 2; // Game Over
      saveGameScore(0, gameScore);
      return;
    }
  }

  // Food check
  if (snakeBody[0].x == snakeFood.x && snakeBody[0].y == snakeFood.y) {
    if (snakeLen < SNAKE_MAX_LEN - 1) snakeLen++;
    gameScore += 10;
    spawnSnakeFood();
    if (snakeSpeedMs > 60) snakeSpeedMs -= 2; // Accelerate
    soundPlayTick();
    triggerRgbFlash(0, 255, 60, 150); // Emerald flash
  }
}

inline void renderSnake(U8G2& u8g2) {
  // Border arena
  u8g2.drawFrame(0, 0, 128, 64);

  // Food
  u8g2.drawBox(snakeFood.x * 4 + 1, snakeFood.y * 4 + 1, 2, 2);

  // Snake
  for (int i = 0; i < snakeLen; i++) {
    if (i == 0) {
      u8g2.drawBox(snakeBody[i].x * 4, snakeBody[i].y * 4, 4, 4);
    } else {
      u8g2.drawFrame(snakeBody[i].x * 4, snakeBody[i].y * 4, 4, 4);
    }
  }

  // HUD Score
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(3, 7);
  u8g2.print("SCORE:");
  u8g2.print(gameScore);
}

// ====================================================================
// GAME 2: BRICK BREAKER / RETRO PONG
// ====================================================================
static int16_t paddleX = 54;
#define PADDLE_W 22
#define PADDLE_H 3
#define PADDLE_Y 60
static float ballX = 64.0f;
static float ballY = 40.0f;
static float ballVx = 1.3f;
static float ballVy = -1.3f;
#define BRICK_ROWS 3
#define BRICK_COLS 8
static bool bricks[BRICK_ROWS][BRICK_COLS];
static unsigned long lastPongTick = 0;

inline void initPong() {
  paddleX = 53;
  ballX = 64.0f;
  ballY = 45.0f;
  ballVx = 1.2f;
  ballVy = -1.2f;
  gameScore = 0;
  lastPongTick = millis();
  for (int r = 0; r < BRICK_ROWS; r++) {
    for (int c = 0; c < BRICK_COLS; c++) {
      bricks[r][c] = true;
    }
  }
}

inline void updatePong() {
  unsigned long now = millis();
  if (now - lastPongTick < 25) return;
  lastPongTick = now;

  ballX += ballVx;
  ballY += ballVy;

  // Wall collisions (Left & Right)
  if (ballX <= 1.0f) { ballX = 1.0f; ballVx = -ballVx; soundPlayTick(); }
  else if (ballX >= 126.0f) { ballX = 126.0f; ballVx = -ballVx; soundPlayTick(); }

  // Top wall
  if (ballY <= 1.0f) { ballY = 1.0f; ballVy = -ballVy; soundPlayTick(); }

  // Bottom paddle collision
  if (ballY >= PADDLE_Y - 2 && ballY <= PADDLE_Y + 1) {
    if (ballX >= paddleX && ballX <= paddleX + PADDLE_W) {
      ballVy = -fabs(ballVy);
      // Angle deflection based on hit position
      float offset = (ballX - (paddleX + PADDLE_W / 2.0f)) / (PADDLE_W / 2.0f);
      ballVx = offset * 1.8f;
      soundPlaySelect();
      triggerRgbFlash(0, 180, 255, 80);
    }
  }

  // Bottom floor (Ball lost)
  if (ballY > 64.0f) {
    gameState = 2; // Game Over
    saveGameScore(1, gameScore);
    return;
  }

  // Brick collisions
  int remainingBricks = 0;
  for (int r = 0; r < BRICK_ROWS; r++) {
    int by = 8 + (r * 7);
    for (int c = 0; c < BRICK_COLS; c++) {
      if (bricks[r][c]) {
        remainingBricks++;
        int bx = 4 + (c * 15);
        if (ballX >= bx && ballX <= bx + 13 && ballY >= by && ballY <= by + 5) {
          bricks[r][c] = false;
          ballVy = -ballVy;
          gameScore += 10;
          soundPlayTick();
          triggerRgbFlash(0, 255, 100, 100);
          break;
        }
      }
    }
  }

  // Cleared all bricks -> re-spawn rows with higher speed!
  if (remainingBricks == 0) {
    for (int r = 0; r < BRICK_ROWS; r++) {
      for (int c = 0; c < BRICK_COLS; c++) bricks[r][c] = true;
    }
    ballVx *= 1.15f;
    ballVy *= 1.15f;
    soundPlaySuccess();
  }
}

inline void renderPong(U8G2& u8g2) {
  // Arena border
  u8g2.drawFrame(0, 0, 128, 64);

  // Draw Bricks
  for (int r = 0; r < BRICK_ROWS; r++) {
    int by = 8 + (r * 7);
    for (int c = 0; c < BRICK_COLS; c++) {
      if (bricks[r][c]) {
        u8g2.drawBox(4 + (c * 15), by, 13, 5);
      }
    }
  }

  // Draw Paddle
  u8g2.drawBox(paddleX, PADDLE_Y, PADDLE_W, PADDLE_H);

  // Draw Ball
  u8g2.drawBox((int)ballX - 1, (int)ballY - 1, 3, 3);

  // Score HUD
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(3, 6);
  u8g2.print("SCORE:");
  u8g2.print(gameScore);
}

// ====================================================================
// GAME 3: SPACE INVADERS
// ====================================================================
static int16_t shipX = 59;
#define SHIP_Y 57
#define SHIP_W 9
#define SHIP_H 5
#define MAX_BULLETS 3
struct Bullet { int8_t x, y; bool active; };
static Bullet playerBullets[MAX_BULLETS];
#define ALIEN_ROWS 2
#define ALIEN_COLS 6
static bool aliens[ALIEN_ROWS][ALIEN_COLS];
static int8_t alienOriginX = 10;
static int8_t alienOriginY = 10;
static int8_t alienDirX = 1;
static unsigned long lastAlienMove = 0;
static unsigned long lastInvadersTick = 0;

inline void initInvaders() {
  shipX = 59;
  alienOriginX = 10;
  alienOriginY = 8;
  alienDirX = 1;
  gameScore = 0;
  lastInvadersTick = millis();
  lastAlienMove = millis();
  for (int i = 0; i < MAX_BULLETS; i++) playerBullets[i].active = false;
  for (int r = 0; r < ALIEN_ROWS; r++) {
    for (int c = 0; c < ALIEN_COLS; c++) aliens[r][c] = true;
  }
}

inline void updateInvaders() {
  unsigned long now = millis();
  if (now - lastInvadersTick < 30) return;
  lastInvadersTick = now;

  // Move Bullets
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (playerBullets[i].active) {
      playerBullets[i].y -= 3;
      if (playerBullets[i].y < 2) playerBullets[i].active = false;
    }
  }

  // Move Aliens
  if (now - lastAlienMove > 350) {
    lastAlienMove = now;
    alienOriginX += (alienDirX * 3);
    if (alienOriginX > 45 || alienOriginX < 4) {
      alienDirX = -alienDirX;
      alienOriginY += 3;
    }
  }

  // Bullet-Alien collisions
  int activeAlienCount = 0;
  for (int r = 0; r < ALIEN_ROWS; r++) {
    int ay = alienOriginY + (r * 10);
    for (int c = 0; c < ALIEN_COLS; c++) {
      if (aliens[r][c]) {
        activeAlienCount++;
        int ax = alienOriginX + (c * 13);
        // Alien reaches ship line -> Game Over!
        if (ay + 6 >= SHIP_Y) {
          gameState = 2;
          saveGameScore(2, gameScore);
          return;
        }
        for (int b = 0; b < MAX_BULLETS; b++) {
          if (playerBullets[b].active) {
            if (playerBullets[b].x >= ax && playerBullets[b].x <= ax + 9 &&
                playerBullets[b].y >= ay && playerBullets[b].y <= ay + 7) {
              aliens[r][c] = false;
              playerBullets[b].active = false;
              gameScore += 20;
              soundPlayTick();
              triggerRgbFlash(0, 255, 200, 100);
              break;
            }
          }
        }
      }
    }
  }

  // Wave cleared -> Respawn lower!
  if (activeAlienCount == 0) {
    for (int r = 0; r < ALIEN_ROWS; r++) {
      for (int c = 0; c < ALIEN_COLS; c++) aliens[r][c] = true;
    }
    alienOriginX = 10;
    alienOriginY = min(alienOriginY + 2, 24);
    soundPlaySuccess();
  }
}

inline void fireBullet() {
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (!playerBullets[i].active) {
      playerBullets[i].x = shipX + 4;
      playerBullets[i].y = SHIP_Y - 2;
      playerBullets[i].active = true;
      soundPlaySelect();
      break;
    }
  }
}

inline void renderInvaders(U8G2& u8g2) {
  // Draw Aliens
  for (int r = 0; r < ALIEN_ROWS; r++) {
    int ay = alienOriginY + (r * 10);
    for (int c = 0; c < ALIEN_COLS; c++) {
      if (aliens[r][c]) {
        int ax = alienOriginX + (c * 13);
        // Alien Sprite
        u8g2.drawFrame(ax, ay, 9, 6);
        u8g2.drawPixel(ax + 2, ay + 2);
        u8g2.drawPixel(ax + 6, ay + 2);
        u8g2.drawPixel(ax + 4, ay + 4);
      }
    }
  }

  // Draw Player Ship
  u8g2.drawBox(shipX + 3, SHIP_Y, 3, 2);
  u8g2.drawBox(shipX, SHIP_Y + 2, SHIP_W, 3);

  // Draw Bullets
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (playerBullets[i].active) {
      u8g2.drawVLine(playerBullets[i].x, playerBullets[i].y, 3);
    }
  }

  // Top HUD
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(2, 6);
  u8g2.print("SCORE:");
  u8g2.print(gameScore);
}

// ====================================================================
// GAME 4: FLAPPY PIXEL
// ====================================================================
static float birdY = 30.0f;
static float birdVy = 0.0f;
#define FLAPPY_GRAVITY 0.22f
#define FLAPPY_JUMP -2.3f
#define PIPE_COUNT 2
struct Pipe { float x; int8_t gapY; bool passed; };
static Pipe pipes[PIPE_COUNT];
static unsigned long lastFlappyTick = 0;

inline void initFlappy() {
  birdY = 30.0f;
  birdVy = 0.0f;
  gameScore = 0;
  lastFlappyTick = millis();
  pipes[0].x = 120.0f;
  pipes[0].gapY = 28;
  pipes[0].passed = false;
  pipes[1].x = 188.0f;
  pipes[1].gapY = 34;
  pipes[1].passed = false;
}

inline void updateFlappy() {
  unsigned long now = millis();
  if (now - lastFlappyTick < 30) return;
  lastFlappyTick = now;

  birdVy += FLAPPY_GRAVITY;
  birdY += birdVy;

  // Floor / Ceiling crash
  if (birdY <= 1.0f || birdY >= 58.0f) {
    gameState = 2; // Game Over
    saveGameScore(3, gameScore);
    return;
  }

  // Update Pipes
  for (int i = 0; i < PIPE_COUNT; i++) {
    pipes[i].x -= 1.6f;

    // Passing pipe score
    if (!pipes[i].passed && pipes[i].x < 24.0f) {
      pipes[i].passed = true;
      gameScore += 1;
      soundPlayTick();
      triggerRgbFlash(0, 255, 60, 100);
    }

    // Recycle pipe
    if (pipes[i].x < -12.0f) {
      pipes[i].x = 128.0f;
      pipes[i].gapY = random(18, 44);
      pipes[i].passed = false;
    }

    // Collision check: Bird is at x = 24..28, y = birdY..birdY+4
    if (pipes[i].x < 29.0f && pipes[i].x + 10.0f > 24.0f) {
      if (birdY < pipes[i].gapY - 11 || birdY + 4 > pipes[i].gapY + 11) {
        gameState = 2; // Game Over
        saveGameScore(3, gameScore);
        return;
      }
    }
  }
}

inline void renderFlappy(U8G2& u8g2) {
  // Ground
  u8g2.drawHLine(0, 62, 128);

  // Pipes (Gap is 22px high)
  for (int i = 0; i < PIPE_COUNT; i++) {
    if (pipes[i].x >= -12.0f && pipes[i].x <= 128.0f) {
      int px = (int)pipes[i].x;
      int gapTop = pipes[i].gapY - 11;
      int gapBottom = pipes[i].gapY + 11;
      if (gapTop > 0) u8g2.drawBox(px, 0, 10, gapTop);
      if (gapBottom < 62) u8g2.drawBox(px, gapBottom, 10, 62 - gapBottom);
    }
  }

  // Bird (5x4)
  int by = (int)birdY;
  u8g2.drawBox(24, by, 5, 4);
  u8g2.drawPixel(27, by + 1); // Eye

  // Score HUD
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.setCursor(60, 10);
  u8g2.print(gameScore);
}

// ====================================================================
// MASTER GAME ENGINE CONTROLLER & RENDERER
// ====================================================================
inline void setupGames() {
  loadGameScores();
  activeGameId = 0;
  gameState = 0; // Menu
}

inline void startActiveGame() {
  gameState = 1; // Playing
  if (activeGameId == 0) initSnake();
  else if (activeGameId == 1) initPong();
  else if (activeGameId == 2) initInvaders();
  else if (activeGameId == 3) initFlappy();
  soundPlaySelect();
  triggerRgbFlash(0, 200, 255, 250);
}

inline void updateGamesLoop() {
  if (gameState != 1) return; // Only update while playing
  if (activeGameId == 0) updateSnake();
  else if (activeGameId == 1) updatePong();
  else if (activeGameId == 2) updateInvaders();
  else if (activeGameId == 3) updateFlappy();
}

inline void handleGameInput(int btnCode, bool isHold) {
  // btnCode: 1 = Left, 2 = Right, 3 = Select, 4 = BLE/Action, 5 = Touch
  if (gameState == 0) {
    // GAME MENU
    if (btnCode == 1) { // Left
      activeGameId = (activeGameId + 3) % 4;
      soundPlayTick();
    } else if (btnCode == 2) { // Right
      activeGameId = (activeGameId + 1) % 4;
      soundPlayTick();
    } else if (btnCode == 3 || btnCode == 4) { // Select or BLE
      startActiveGame();
    } else if (btnCode == 5) { // Touch
      osState = OS_STATE_CAROUSEL;
      soundPlayBack();
    }
  } else if (gameState == 1) {
    // PLAYING
    if (btnCode == 5) {
      // Touch: Exit to Game Menu
      gameState = 0;
      soundPlayBack();
      return;
    }

    if (activeGameId == 0) { // Snake
      if (btnCode == 1) { // Turn Left
        if (snakeDirX == 1) { snakeDirX = 0; snakeDirY = -1; }
        else if (snakeDirX == -1) { snakeDirX = 0; snakeDirY = 1; }
        else if (snakeDirY == 1) { snakeDirX = 1; snakeDirY = 0; }
        else if (snakeDirY == -1) { snakeDirX = -1; snakeDirY = 0; }
        soundPlayTick();
      } else if (btnCode == 2) { // Turn Right
        if (snakeDirX == 1) { snakeDirX = 0; snakeDirY = 1; }
        else if (snakeDirX == -1) { snakeDirX = 0; snakeDirY = -1; }
        else if (snakeDirY == 1) { snakeDirX = -1; snakeDirY = 0; }
        else if (snakeDirY == -1) { snakeDirX = 1; snakeDirY = 0; }
        soundPlayTick();
      } else if (btnCode == 3) { // Boost speed
        lastSnakeTick = 0;
      }
    } else if (activeGameId == 1) { // Pong
      if (btnCode == 1) { paddleX = max(paddleX - 6, 2); }
      else if (btnCode == 2) { paddleX = min(paddleX + 6, 128 - PADDLE_W - 2); }
    } else if (activeGameId == 2) { // Invaders
      if (btnCode == 1) { shipX = max(shipX - 5, 2); }
      else if (btnCode == 2) { shipX = min(shipX + 5, 128 - SHIP_W - 2); }
      else if (btnCode == 3 || btnCode == 4) { fireBullet(); }
    } else if (activeGameId == 3) { // Flappy
      if (btnCode == 1 || btnCode == 2 || btnCode == 3 || btnCode == 4) {
        birdVy = FLAPPY_JUMP;
        soundPlayTick();
      }
    }
  } else if (gameState == 2) {
    // GAME OVER
    if (btnCode == 3 || btnCode == 4) {
      startActiveGame(); // Restart game
    } else if (btnCode == 5 || btnCode == 1 || btnCode == 2) {
      gameState = 0; // Back to Menu
      soundPlayBack();
    }
  }
}

inline void renderGameEngine(U8G2& u8g2) {
  if (gameState == 0) {
    // ARCADE GAME SELECTOR MENU
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(22, 11, "RETRO ARCADE");
    u8g2.drawHLine(4, 14, 120);

    const char* gameNames[] = { "1. RETRO SNAKE", "2. BRICK BREAKER", "3. SPACE INVADERS", "4. FLAPPY PIXEL" };
    const char* gameDescs[] = { "Nokia style turn & eat", "Deflect ball & smash", "Defend galaxy & shoot", "Tap to flap & glide" };

    u8g2.setFont(u8g2_font_7x13_tr);
    u8g2.setCursor(10, 31);
    u8g2.print(gameNames[activeGameId]);

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(12, 43);
    u8g2.print(gameDescs[activeGameId]);

    u8g2.setCursor(12, 53);
    u8g2.print("HIGH SCORE: ");
    u8g2.print(gameHighScore[activeGameId]);

    u8g2.drawHLine(4, 56, 120);
    u8g2.setCursor(12, 63);
    u8g2.print("◄ / ►: SELECT    SEL: PLAY");
  } else if (gameState == 1) {
    // ACTIVE GAME
    if (activeGameId == 0) renderSnake(u8g2);
    else if (activeGameId == 1) renderPong(u8g2);
    else if (activeGameId == 2) renderInvaders(u8g2);
    else if (activeGameId == 3) renderFlappy(u8g2);
  } else if (gameState == 2) {
    // GAME OVER SCREEN
    u8g2.drawFrame(10, 8, 108, 48);
    u8g2.setFont(u8g2_font_7x13_tr);
    u8g2.drawStr(28, 24, "GAME OVER");

    u8g2.setFont(u8g2_font_5x8_tr);
    u8g2.setCursor(20, 37);
    u8g2.print("SCORE: ");
    u8g2.print(gameScore);

    u8g2.setCursor(68, 37);
    u8g2.print("BEST: ");
    u8g2.print(gameHighScore[activeGameId]);

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(18, 50);
    if (newHighScoreBanner) {
      u8g2.print("★ NEW HIGH SCORE! ★");
    } else {
      u8g2.print("PRESS SELECT TO RETRY");
    }
  }
}
