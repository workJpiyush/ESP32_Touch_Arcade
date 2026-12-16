#pragma once

#include <Arduino.h>
#include <U8g2lib.h>

enum class GameId : uint8_t {
  FlappyBot = 0,
  DinoRun = 1,
  JetpackDodge = 2,
  Count = 3
};

struct InputState {
  bool held = false;
  bool pressed = false;
  bool released = false;
};

struct GameStepResult {
  bool gameOver = false;
  uint32_t score = 0;
};

const char* gameName(GameId id);
const char* gameShortHint(GameId id);
void drawGameMenuIcon(U8G2& disp, GameId id, int16_t x, int16_t y);

void startGame(GameId id);
GameStepResult updateAndRenderGame(
    U8G2& disp,
    GameId id,
    const InputState& input,
    float dtSec,
    unsigned long nowMs);
