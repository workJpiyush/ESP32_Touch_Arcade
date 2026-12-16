#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>

#include "games.h"

namespace {

constexpr int OLED_SDA_PIN = 21;
constexpr int OLED_SCL_PIN = 22;
constexpr uint8_t OLED_I2C_ADDR = 0x3C;

constexpr int TOUCH_DO_PIN = 27;
constexpr unsigned long TOUCH_DEBOUNCE_MS = 22;
constexpr unsigned long FRAME_INTERVAL_MS = 28;  // ~35 FPS
constexpr unsigned long MENU_HOLD_MS = 550;
constexpr unsigned long GAMEOVER_HOLD_MS = 650;
constexpr unsigned long GAMEOVER_GRACE_MS = 500;

enum class ScreenState : uint8_t {
  Menu = 0,
  Playing = 1,
  GameOver = 2
};

U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);
Preferences prefs;

ScreenState screenState = ScreenState::Menu;
GameId selectedGame = GameId::FlappyBot;
uint32_t highScores[static_cast<size_t>(GameId::Count)] = {0, 0, 0};

uint32_t lastScore = 0;
bool isNewBest = false;
unsigned long gameOverAtMs = 0;

int lastRawTouch = LOW;
int stableTouch = LOW;
unsigned long lastTouchChangeMs = 0;
unsigned long touchDownMs = 0;
bool holdTriggered = false;
unsigned long serialActionUntilMs = 0;
bool serialTapQueued = false;

unsigned long lastFrameMs = 0;

void loadHighScores() {
  prefs.begin("touch_arcade", true);
  highScores[0] = prefs.getUInt("hi0", 0);
  highScores[1] = prefs.getUInt("hi1", 0);
  highScores[2] = prefs.getUInt("hi2", 0);
  prefs.end();
}

void saveHighScore(GameId id, uint32_t score) {
  size_t idx = static_cast<size_t>(id);
  if (score > highScores[idx]) {
    highScores[idx] = score;
    isNewBest = true;
    prefs.begin("touch_arcade", false);
    if (idx == 0) prefs.putUInt("hi0", score);
    else if (idx == 1) prefs.putUInt("hi1", score);
    else prefs.putUInt("hi2", score);
    prefs.end();
  }
}

void launchSelectedGame(unsigned long nowMs) {
  startGame(selectedGame);
  screenState = ScreenState::Playing;
  holdTriggered = true;
  lastFrameMs = nowMs;

  Serial.print(F("[PLAY] Starting "));
  Serial.println(gameName(selectedGame));
}

InputState pollInput(unsigned long nowMs) {
  InputState st;
  int raw = digitalRead(TOUCH_DO_PIN);
  if (raw != lastRawTouch) {
    lastRawTouch = raw;
    lastTouchChangeMs = nowMs;
  }

  bool prevHeld = (stableTouch == HIGH);
  if ((nowMs - lastTouchChangeMs) >= TOUCH_DEBOUNCE_MS && raw != stableTouch) {
    stableTouch = raw;
    if (stableTouch == HIGH) {
      touchDownMs = nowMs;
      holdTriggered = false;
      st.pressed = true;
    } else {
      st.released = true;
    }
  }

  if (serialTapQueued) {
    serialTapQueued = false;
    st.pressed = true;
    if (!prevHeld) st.released = true;
  }

  st.held = (stableTouch == HIGH) || (nowMs < serialActionUntilMs);
  return st;
}

void pollSerial(unsigned long nowMs) {
  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());
    if (c == ' ' || c == 'w' || c == 'W') {
      serialTapQueued = true;
      serialActionUntilMs = nowMs + 180;
    } else if (c >= '1' && c <= '3') {
      selectedGame = static_cast<GameId>(c - '1');
      launchSelectedGame(nowMs);
    } else if (c == 'm' || c == 'M') {
      screenState = ScreenState::Menu;
      Serial.println(F("[MENU] Returned to menu"));
    }
  }
}

void renderMenu(unsigned long nowMs) {
  display.setFont(u8g2_font_5x7_tf);
  display.setCursor(11, 8);
  display.print(F("ESP32 TOUCH ARCADE"));
  display.drawHLine(0, 10, 128);

  for (uint8_t i = 0; i < static_cast<uint8_t>(GameId::Count); i++) {
    GameId id = static_cast<GameId>(i);
    int16_t rowY = 13 + i * 13;
    bool active = (id == selectedGame);

    if (active) {
      display.drawRBox(2, rowY, 124, 12, 2);
      display.setDrawColor(0);
    }

    drawGameMenuIcon(display, id, 6, rowY + 1);
    display.setCursor(22, rowY + 9);
    display.print(gameName(id));

    display.setCursor(92, rowY + 9);
    display.print(F("HI:"));
    display.print(highScores[i]);

    display.setDrawColor(1);
  }

  // Bottom hint + live hold progress bar
  display.drawHLine(0, 53, 128);
  if (stableTouch == HIGH && !holdTriggered) {
    unsigned long heldMs = nowMs - touchDownMs;
    int barW = constrain(static_cast<int>((heldMs * 124UL) / MENU_HOLD_MS), 0, 124);
    display.drawFrame(2, 55, 124, 8);
    display.drawBox(2, 55, barW, 8);
  } else {
    display.setCursor(4, 62);
    display.print(F("TAP:NEXT   HOLD:PLAY"));
  }
}

void renderGameOver(unsigned long nowMs) {
  display.drawRFrame(6, 4, 116, 46, 4);
  display.setFont(u8g2_font_6x10_tf);
  display.setCursor(37, 16);
  display.print(F("GAME OVER"));

  display.setFont(u8g2_font_5x7_tf);
  display.setCursor(16, 28);
  display.print(gameName(selectedGame));
  display.setCursor(86, 28);
  display.print(F("S:"));
  display.print(lastScore);

  display.setCursor(16, 40);
  display.print(F("BEST: "));
  display.print(highScores[static_cast<size_t>(selectedGame)]);
  if (isNewBest && ((nowMs / 250) % 2 == 0)) {
    display.setCursor(74, 40);
    display.print(F("NEW BEST!"));
  }

  if (stableTouch == HIGH && !holdTriggered && (nowMs - gameOverAtMs) >= GAMEOVER_GRACE_MS) {
    unsigned long heldMs = nowMs - touchDownMs;
    int barW = constrain(static_cast<int>((heldMs * 124UL) / GAMEOVER_HOLD_MS), 0, 124);
    display.drawFrame(2, 54, 124, 8);
    display.drawBox(2, 54, barW, 8);
  } else {
    display.setCursor(4, 61);
    display.print(F("TAP:RETRY  HOLD:MENU"));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(400);

  pinMode(TOUCH_DO_PIN, INPUT);
  randomSeed(esp_random());
  loadHighScores();

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  display.setI2CAddress(OLED_I2C_ADDR << 1);
  display.setBusClock(400000);
  display.begin();

  lastFrameMs = millis();

  Serial.println();
  Serial.println(F("=========================================="));
  Serial.println(F(" ESP32 Touch Arcade (Flappy/Dino/Jetpack)"));
  Serial.println(F("=========================================="));
  Serial.println(F("[INIT] OLED: SH1106 128x64 @ 0x3C (SDA=21, SCL=22)"));
  Serial.println(F("[INIT] Touch (GPIO 27): Tap=Next/Action, Hold=Start/Menu"));
  Serial.println(F("[INIT] Serial: '1'-'3' launch game, SPACE/'w'=action, 'm'=menu"));
  Serial.print(F("[INIT] Saved High Scores -> Flappy="));
  Serial.print(highScores[0]);
  Serial.print(F(", Dino="));
  Serial.print(highScores[1]);
  Serial.print(F(", Jetpack="));
  Serial.println(highScores[2]);
}

void loop() {
  unsigned long nowMs = millis();
  pollSerial(nowMs);
  InputState input = pollInput(nowMs);

  // State transitions handle Menu / GameOver immediately on touch events
  if (screenState == ScreenState::Menu) {
    if (stableTouch == HIGH && !holdTriggered && (nowMs - touchDownMs) >= MENU_HOLD_MS) {
      launchSelectedGame(nowMs);
      return;
    }
    if (input.released && !holdTriggered) {
      uint8_t nextIdx =
          (static_cast<uint8_t>(selectedGame) + 1) % static_cast<uint8_t>(GameId::Count);
      selectedGame = static_cast<GameId>(nextIdx);
      Serial.print(F("[MENU] Selected: "));
      Serial.println(gameName(selectedGame));
    }
  } else if (screenState == ScreenState::GameOver) {
    if ((nowMs - gameOverAtMs) >= GAMEOVER_GRACE_MS) {
      if (stableTouch == HIGH && !holdTriggered && (nowMs - touchDownMs) >= GAMEOVER_HOLD_MS) {
        holdTriggered = true;
        screenState = ScreenState::Menu;
        Serial.println(F("[MENU] Returned to arcade menu"));
      } else if (input.released && !holdTriggered) {
        launchSelectedGame(nowMs);
        return;
      }
    }
  }

  if (screenState == ScreenState::Playing) {
    // Run physics & render at target frame rate, capturing presses immediately
    static bool queuedPress = false;
    if (input.pressed) queuedPress = true;

    if ((nowMs - lastFrameMs) >= FRAME_INTERVAL_MS) {
      float dtSec = min(0.05f, (nowMs - lastFrameMs) / 1000.0f);
      lastFrameMs = nowMs;

      InputState stepInput = input;
      stepInput.pressed = queuedPress;
      queuedPress = false;

      display.clearBuffer();
      display.setDrawColor(1);
      GameStepResult res = updateAndRenderGame(display, selectedGame, stepInput, dtSec, nowMs);
      display.sendBuffer();

      if (res.gameOver) {
        lastScore = res.score;
        isNewBest = false;
        saveHighScore(selectedGame, lastScore);
        screenState = ScreenState::GameOver;
        gameOverAtMs = nowMs;
        holdTriggered = (stableTouch == HIGH);

        Serial.print(F("[OVER] "));
        Serial.print(gameName(selectedGame));
        Serial.print(F(" score="));
        Serial.print(lastScore);
        Serial.print(F(" best="));
        Serial.println(highScores[static_cast<size_t>(selectedGame)]);
      }
    }
  } else if ((nowMs - lastFrameMs) >= FRAME_INTERVAL_MS) {
    lastFrameMs = nowMs;
    display.clearBuffer();
    display.setDrawColor(1);
    if (screenState == ScreenState::Menu) {
      renderMenu(nowMs);
    } else {
      renderGameOver(nowMs);
    }
    display.sendBuffer();
  }
}
