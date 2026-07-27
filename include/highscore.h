#ifndef HIGHSCORE_H
#define HIGHSCORE_H

#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

class HighScoreManager {
private:
    const char* filePath = "/highscores.json";
    
    // Store top 1 score per game for MVP
    long scoreTetris = 0;
    long scoreDino = 0;

public:
    void begin() {
        if (!LittleFS.begin(true)) {
            Serial.println(F("LittleFS Mount Failed"));
            return;
        }
        load();
    }

    void load() {
        if (!LittleFS.exists(filePath)) return;
        
        File file = LittleFS.open(filePath, "r");
        if (!file) return;

        StaticJsonDocument<256> doc;
        DeserializationError error = deserializeJson(doc, file);
        file.close();

        if (!error) {
            scoreTetris = doc["tetris"] | 0;
            scoreDino = doc["dino"] | 0;
        }
    }

    void save() {
        StaticJsonDocument<256> doc;
        doc["tetris"] = scoreTetris;
        doc["dino"] = scoreDino;

        File file = LittleFS.open(filePath, "w");
        if (file) {
            serializeJson(doc, file);
            file.close();
        }
    }

    bool checkAndSaveScore(const char* gameTitle, long newScore) {
        bool isHighScore = false;
        
        if (strcmp(gameTitle, "TETRIS") == 0) {
            if (newScore > scoreTetris) {
                scoreTetris = newScore;
                isHighScore = true;
            }
        } else if (strcmp(gameTitle, "DINO RUN") == 0) {
            if (newScore > scoreDino) {
                scoreDino = newScore;
                isHighScore = true;
            }
        }
        
        if (isHighScore) save();
        return isHighScore;
    }

    long getHighScore(const char* gameTitle) {
        if (strcmp(gameTitle, "TETRIS") == 0) return scoreTetris;
        if (strcmp(gameTitle, "DINO RUN") == 0) return scoreDino;
        return 0;
    }
};

extern HighScoreManager highScores;

#endif // HIGHSCORE_H
