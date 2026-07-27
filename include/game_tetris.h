#ifndef GAME_TETRIS_H
#define GAME_TETRIS_H

#include "game_engine.h"

// 10x16 Grid for 128x160 TFT (each block is 10x10, leaving 28px for borders)
#define GRID_W 10
#define GRID_H 16
#define BLOCK_SIZE 10
#define OFFSET_X 14
#define OFFSET_Y 0

// 7 Tetromino types
const int tetrominoes[7][4][4] = {
    {{0,0,0,0}, {1,1,1,1}, {0,0,0,0}, {0,0,0,0}}, // I - Cyan
    {{0,0,0,0}, {0,1,1,0}, {0,1,1,0}, {0,0,0,0}}, // O - Yellow
    {{0,0,0,0}, {0,1,1,0}, {1,1,0,0}, {0,0,0,0}}, // S - Green
    {{0,0,0,0}, {1,1,0,0}, {0,1,1,0}, {0,0,0,0}}, // Z - Red
    {{0,0,0,0}, {1,1,1,0}, {0,0,1,0}, {0,0,0,0}}, // L - Orange
    {{0,0,0,0}, {1,1,1,0}, {1,0,0,0}, {0,0,0,0}}, // J - Blue
    {{0,0,0,0}, {1,1,1,0}, {0,1,0,0}, {0,0,0,0}}  // T - Magenta
};

const uint16_t colors[8] = {
    COLOR_BLACK, COLOR_CYAN, COLOR_YELLOW, COLOR_GREEN, 
    COLOR_RED, 0xFD20 /* Orange */, COLOR_BLUE, COLOR_MAGENTA
};

class GameTetris : public Game {
private:
    int grid[GRID_W][GRID_H];
    int currentPiece[4][4];
    int pieceX, pieceY;
    int pieceType;
    long score = 0;
    int level = 1;
    bool gameOver = false;
    int fallTicks = 0;
    int fallSpeed = 20; // Lower is faster

public:
    void init() override {
        score = 0;
        level = 1;
        gameOver = false;
        fallSpeed = 20;
        memset(grid, 0, sizeof(grid));
        spawnPiece();
        tftDisplay.clear();
        drawGrid();
    }

    void update(InputState input) override {
        if (gameOver) return;

        // Two-button Tetris controls:
        // Left tap: Move Left
        // Right tap: Move Right
        // Left hold: Rotate
        // Right hold: Soft drop
        
        bool needsRedraw = false;
        
        if (input == INPUT_LEFT_PRESSED) {
            if (canMove(pieceX - 1, pieceY, currentPiece)) { pieceX--; needsRedraw = true; }
        } else if (input == INPUT_RIGHT_PRESSED) {
            if (canMove(pieceX + 1, pieceY, currentPiece)) { pieceX++; needsRedraw = true; }
        } else if (input == INPUT_LEFT_HELD) {
            rotatePiece();
            needsRedraw = true;
        } else if (input == INPUT_RIGHT_HELD) {
            if (canMove(pieceX, pieceY + 1, currentPiece)) { pieceY++; needsRedraw = true; }
        }

        fallTicks++;
        if (fallTicks >= fallSpeed) {
            fallTicks = 0;
            if (canMove(pieceX, pieceY + 1, currentPiece)) {
                pieceY++;
                needsRedraw = true;
            } else {
                lockPiece();
                clearLines();
                spawnPiece();
                needsRedraw = true;
                if (!canMove(pieceX, pieceY, currentPiece)) {
                    gameOver = true;
                }
            }
        }

        if (needsRedraw && !gameOver) {
            drawGrid(); // Optimized partial redraw would be better, full for now
        }
    }

    void render() override {
        // Handled in update for optimization, but GameEngine calls this.
    }

    void renderHUD() override {
        oledDisplay.renderHUD("TETRIS", score, level);
    }

    bool isGameOver() override { return gameOver; }
    long getScore() override { return score; }
    const char* getTitle() override { return "TETRIS"; }

private:
    void spawnPiece() {
        pieceType = random(0, 7);
        memcpy(currentPiece, tetrominoes[pieceType], sizeof(currentPiece));
        pieceX = GRID_W / 2 - 2;
        pieceY = 0;
    }

    bool canMove(int x, int y, int piece[4][4]) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                if (piece[j][i]) {
                    int nx = x + i;
                    int ny = y + j;
                    if (nx < 0 || nx >= GRID_W || ny >= GRID_H || (ny >= 0 && grid[nx][ny])) {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    void rotatePiece() {
        int temp[4][4];
        // Rotate 90 degrees clockwise
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                temp[i][j] = currentPiece[3 - j][i];
            }
        }
        if (canMove(pieceX, pieceY, temp)) {
            memcpy(currentPiece, temp, sizeof(currentPiece));
        }
    }

    void lockPiece() {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                if (currentPiece[j][i]) {
                    if (pieceY + j >= 0) {
                        grid[pieceX + i][pieceY + j] = pieceType + 1;
                    }
                }
            }
        }
    }

    void clearLines() {
        int linesCleared = 0;
        for (int y = GRID_H - 1; y >= 0; y--) {
            bool full = true;
            for (int x = 0; x < GRID_W; x++) {
                if (grid[x][y] == 0) { full = false; break; }
            }
            if (full) {
                linesCleared++;
                for (int yy = y; yy > 0; yy--) {
                    for (int x = 0; x < GRID_W; x++) {
                        grid[x][yy] = grid[x][yy - 1];
                    }
                }
                for (int x = 0; x < GRID_W; x++) grid[x][0] = 0;
                y++; // Re-check this line
            }
        }
        if (linesCleared > 0) {
            score += linesCleared * linesCleared * 100 * level;
            if (score > level * 1000) {
                level++;
                fallSpeed = max(2, fallSpeed - 2);
            }
        }
    }

    void drawGrid() {
        Adafruit_ST7735& tft = tftDisplay.get();
        // Draw borders
        tft.drawRect(OFFSET_X - 1, OFFSET_Y - 1, (GRID_W * BLOCK_SIZE) + 2, (GRID_H * BLOCK_SIZE) + 2, COLOR_WHITE);

        // Draw locked blocks
        for (int x = 0; x < GRID_W; x++) {
            for (int y = 0; y < GRID_H; y++) {
                uint16_t c = grid[x][y] ? colors[grid[x][y]] : COLOR_BLACK;
                tft.fillRect(OFFSET_X + x * BLOCK_SIZE, OFFSET_Y + y * BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE, c);
                if (grid[x][y]) tft.drawRect(OFFSET_X + x * BLOCK_SIZE, OFFSET_Y + y * BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE, COLOR_WHITE);
            }
        }
        
        // Draw falling piece
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                if (currentPiece[j][i]) {
                    int dx = pieceX + i;
                    int dy = pieceY + j;
                    if (dy >= 0) {
                        tft.fillRect(OFFSET_X + dx * BLOCK_SIZE, OFFSET_Y + dy * BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE, colors[pieceType + 1]);
                        tft.drawRect(OFFSET_X + dx * BLOCK_SIZE, OFFSET_Y + dy * BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE, COLOR_WHITE);
                    }
                }
            }
        }
    }
};

#endif // GAME_TETRIS_H
