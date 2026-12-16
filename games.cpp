#include "games.h"

#include <math.h>

namespace {

constexpr int16_t SCREEN_W = 128;
constexpr int16_t SCREEN_H = 64;

struct Particle {
  float x = 0.0f;
  float y = 0.0f;
  float vx = 0.0f;
  float vy = 0.0f;
  float life = 0.0f;
};

constexpr int MAX_PARTICLES = 18;
Particle particles[MAX_PARTICLES];
unsigned long shakeUntilMs = 0;

void clearEffects() {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    particles[i].life = 0.0f;
  }
  shakeUntilMs = 0;
}

void spawnParticles(float x, float y, int count, float speed, float lifeSec) {
  int spawned = 0;
  for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
    if (particles[i].life <= 0.0f) {
      float ang = (random(0, 628) / 100.0f);
      float spd = speed * (0.4f + random(0, 80) / 100.0f);
      particles[i].x = x;
      particles[i].y = y;
      particles[i].vx = cosf(ang) * spd;
      particles[i].vy = sinf(ang) * spd;
      particles[i].life = lifeSec;
      spawned++;
    }
  }
}

void spawnExhaustParticle(float x, float y) {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].life <= 0.0f) {
      particles[i].x = x;
      particles[i].y = y;
      particles[i].vx = -42.0f - random(0, 25);
      particles[i].vy = 25.0f + random(-12, 25);
      particles[i].life = 0.24f;
      return;
    }
  }
}

void updateAndDrawParticles(U8G2& disp, float dtSec, int16_t ox, int16_t oy) {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].life > 0.0f) {
      particles[i].x += particles[i].vx * dtSec;
      particles[i].y += particles[i].vy * dtSec;
      particles[i].life -= dtSec;
      if (particles[i].life > 0.0f) {
        int16_t px = static_cast<int16_t>(particles[i].x) + ox;
        int16_t py = static_cast<int16_t>(particles[i].y) + oy;
        if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) {
          disp.drawPixel(px, py);
          if (particles[i].life > 0.2f && px + 1 < SCREEN_W) {
            disp.drawPixel(px + 1, py);
          }
        }
      }
    }
  }
}

void getShakeOffset(unsigned long nowMs, int16_t& ox, int16_t& oy) {
  if (nowMs < shakeUntilMs) {
    ox = static_cast<int16_t>(random(-2, 3));
    oy = static_cast<int16_t>(random(-2, 3));
  } else {
    ox = 0;
    oy = 0;
  }
}

bool rectsOverlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
  return (ax < bx + bw) && (ax + aw > bx) && (ay < by + bh) && (ay + ah > by);
}

// ============================================================================
// Game 1: FLAPPY BOT
// ============================================================================
namespace Flappy {

constexpr float BIRD_X = 24.0f;
constexpr float BIRD_W = 10.0f;
constexpr float BIRD_H = 8.0f;
constexpr float PIPE_W = 12.0f;
constexpr float GROUND_Y = 59.0f;

struct Pipe {
  float x = 0.0f;
  float gapY = 28.0f;
  float gapH = 25.0f;
  bool passed = false;
  bool hasCoin = false;
  bool coinCollected = false;
};

float birdY = 28.0f;
float birdVy = 0.0f;
float groundScroll = 0.0f;
uint32_t score = 0;
Pipe pipes[2];
unsigned long lastFlapMs = 0;

void spawnPipe(Pipe& p, float xPos) {
  p.x = xPos;
  p.gapH = max(20.0f, 26.0f - (score * 0.25f));
  float minCenter = 13.0f + p.gapH * 0.5f;
  float maxCenter = GROUND_Y - 7.0f - p.gapH * 0.5f;
  p.gapY = random(static_cast<long>(minCenter), static_cast<long>(maxCenter + 1));
  p.passed = false;
  p.hasCoin = (random(0, 100) < 55);
  p.coinCollected = false;
}

void init() {
  birdY = 26.0f;
  birdVy = -50.0f;
  groundScroll = 0.0f;
  score = 0;
  lastFlapMs = 0;
  spawnPipe(pipes[0], 116.0f);
  spawnPipe(pipes[1], 184.0f);
}

GameStepResult step(U8G2& disp, const InputState& input, float dtSec, unsigned long nowMs) {
  if (input.pressed) {
    birdVy = -108.0f;
    lastFlapMs = nowMs;
    spawnParticles(BIRD_X + 2.0f, birdY + 6.0f, 3, 28.0f, 0.2f);
  }

  birdVy += 265.0f * dtSec;
  birdVy = min(birdVy, 155.0f);
  birdY += birdVy * dtSec;

  float speed = min(66.0f, 44.0f + score * 0.9f);
  groundScroll = fmodf(groundScroll + speed * dtSec, 8.0f);

  bool hit = (birdY < 1.0f) || (birdY + BIRD_H >= GROUND_Y);

  for (int i = 0; i < 2; i++) {
    pipes[i].x -= speed * dtSec;
    if (pipes[i].x + PIPE_W < 0.0f) {
      float otherX = pipes[1 - i].x;
      spawnPipe(pipes[i], max(130.0f, otherX + 68.0f));
    }

    if (!pipes[i].passed && (pipes[i].x + PIPE_W < BIRD_X)) {
      pipes[i].passed = true;
      score++;
    }

    float topH = pipes[i].gapY - pipes[i].gapH * 0.5f;
    float botY = pipes[i].gapY + pipes[i].gapH * 0.5f;

    if (rectsOverlap(BIRD_X + 1, birdY + 1, BIRD_W - 2, BIRD_H - 2, pipes[i].x, 0, PIPE_W, topH) ||
        rectsOverlap(BIRD_X + 1, birdY + 1, BIRD_W - 2, BIRD_H - 2, pipes[i].x, botY, PIPE_W, GROUND_Y - botY)) {
      hit = true;
    }

    if (pipes[i].hasCoin && !pipes[i].coinCollected) {
      float cx = pipes[i].x + PIPE_W * 0.5f;
      float cy = pipes[i].gapY;
      if (rectsOverlap(BIRD_X, birdY, BIRD_W, BIRD_H, cx - 3, cy - 3, 6, 6)) {
        pipes[i].coinCollected = true;
        score += 2;
        spawnParticles(cx, cy, 7, 50.0f, 0.35f);
      }
    }
  }

  if (hit) {
    shakeUntilMs = nowMs + 220;
    spawnParticles(BIRD_X + 5, birdY + 4, 12, 70.0f, 0.45f);
  }

  int16_t ox, oy;
  getShakeOffset(nowMs, ox, oy);

  // Pipes + Coins
  for (int i = 0; i < 2; i++) {
    int16_t px = static_cast<int16_t>(pipes[i].x) + ox;
    int16_t topH = static_cast<int16_t>(pipes[i].gapY - pipes[i].gapH * 0.5f);
    int16_t botY = static_cast<int16_t>(pipes[i].gapY + pipes[i].gapH * 0.5f);
    if (topH > 2) {
      disp.drawBox(px + 1, oy, PIPE_W - 2, topH - 2);
      disp.drawBox(px, topH - 3 + oy, PIPE_W, 3);
    }
    if (botY < GROUND_Y - 2) {
      disp.drawBox(px, botY + oy, PIPE_W, 3);
      disp.drawBox(px + 1, botY + 3 + oy, PIPE_W - 2, static_cast<int16_t>(GROUND_Y) - botY - 3);
    }

    if (pipes[i].hasCoin && !pipes[i].coinCollected) {
      int16_t cx = px + static_cast<int16_t>(PIPE_W / 2);
      int16_t cy = static_cast<int16_t>(pipes[i].gapY) + oy;
      if ((nowMs / 150) % 2 == 0) {
        disp.drawCircle(cx, cy, 3);
        disp.drawPixel(cx, cy);
      } else {
        disp.drawVLine(cx, cy - 3, 7);
      }
    }
  }

  // Scrolling ground
  disp.drawHLine(0, static_cast<int16_t>(GROUND_Y) + oy, SCREEN_W);
  for (int16_t gx = -static_cast<int16_t>(groundScroll); gx < SCREEN_W; gx += 8) {
    disp.drawLine(gx + ox, static_cast<int16_t>(GROUND_Y) + 1 + oy,
                  gx - 3 + ox, SCREEN_H - 1 + oy);
  }

  // Flappy Bot Sprite
  int16_t bx = static_cast<int16_t>(BIRD_X) + ox;
  int16_t by = static_cast<int16_t>(birdY) + oy;
  disp.drawRBox(bx, by, 10, 8, 2);
  disp.setDrawColor(0);
  disp.drawPixel(bx + 7, by + 2);  // Eye
  disp.setDrawColor(1);
  disp.drawLine(bx + 10, by + 4, bx + 11, by + 4);  // Beak
  bool wingsUp = (nowMs - lastFlapMs) < 130;
  disp.drawBox(bx + 2, wingsUp ? (by - 2) : (by + 4), 4, 2);

  updateAndDrawParticles(disp, dtSec, ox, oy);

  // Score HUD
  disp.setFont(u8g2_font_6x10_tf);
  disp.setCursor(58, 10);
  disp.print(score);

  return {hit, score};
}

}  // namespace Flappy

// ============================================================================
// Game 2: DINO RUN
// ============================================================================
namespace Dino {

constexpr float DINO_X = 14.0f;
constexpr float DINO_W = 10.0f;
constexpr float DINO_H = 13.0f;
constexpr float FLOOR_Y = 56.0f;

enum class ObsKind : uint8_t { SmallCactus, TallCactus, DoubleCactus, Bird };

struct Obstacle {
  float x = 0.0f;
  float y = FLOOR_Y;
  float w = 6.0f;
  float h = 11.0f;
  ObsKind kind = ObsKind::SmallCactus;
};

float dinoY = FLOOR_Y - DINO_H;
float dinoVy = 0.0f;
int jumpsUsed = 0;
float dist = 0.0f;
float cloudX[2] = {45.0f, 105.0f};
Obstacle obs[2];

void spawnObstacle(Obstacle& o, float xPos, uint32_t score) {
  o.x = xPos;
  int roll = (score >= 6) ? random(0, 4) : random(0, 3);
  if (roll == 0) {
    o.kind = ObsKind::SmallCactus;
    o.w = 5;
    o.h = 10;
    o.y = FLOOR_Y - o.h;
  } else if (roll == 1) {
    o.kind = ObsKind::TallCactus;
    o.w = 6;
    o.h = 14;
    o.y = FLOOR_Y - o.h;
  } else if (roll == 2) {
    o.kind = ObsKind::DoubleCactus;
    o.w = 11;
    o.h = 10;
    o.y = FLOOR_Y - o.h;
  } else {
    o.kind = ObsKind::Bird;
    o.w = 11;
    o.h = 7;
    o.y = (random(0, 2) == 0) ? (FLOOR_Y - 19) : (FLOOR_Y - 28);
  }
}

void init() {
  dinoY = FLOOR_Y - DINO_H;
  dinoVy = 0.0f;
  jumpsUsed = 0;
  dist = 0.0f;
  cloudX[0] = 45.0f;
  cloudX[1] = 105.0f;
  spawnObstacle(obs[0], 130.0f, 0);
  spawnObstacle(obs[1], 215.0f, 0);
}

GameStepResult step(U8G2& disp, const InputState& input, float dtSec, unsigned long nowMs) {
  uint32_t score = static_cast<uint32_t>(dist / 10.0f);
  float speed = min(98.0f, 56.0f + score * 0.7f);

  bool onGround = (dinoY >= FLOOR_Y - DINO_H - 0.1f);
  if (onGround) {
    jumpsUsed = 0;
  }

  if (input.pressed && (onGround || jumpsUsed < 2)) {
    dinoVy = (jumpsUsed == 0) ? -152.0f : -132.0f;
    jumpsUsed++;
    spawnParticles(DINO_X + 4, dinoY + DINO_H, 5, 36.0f, 0.25f);
  }

  // Variable jump height when releasing early
  if (!input.held && dinoVy < -45.0f) {
    dinoVy += 260.0f * dtSec;
  }

  dinoVy += 420.0f * dtSec;
  dinoY += dinoVy * dtSec;
  if (dinoY >= FLOOR_Y - DINO_H) {
    dinoY = FLOOR_Y - DINO_H;
    dinoVy = 0.0f;
  }

  dist += speed * dtSec;
  score = static_cast<uint32_t>(dist / 10.0f);

  for (int i = 0; i < 2; i++) {
    cloudX[i] -= speed * 0.25f * dtSec;
    if (cloudX[i] < -18.0f) cloudX[i] = 134.0f;
  }

  bool hit = false;
  for (int i = 0; i < 2; i++) {
    obs[i].x -= speed * dtSec;
    if (obs[i].x + obs[i].w < 0.0f) {
      float spacing = random(64, 98);
      spawnObstacle(obs[i], max(130.0f, obs[1 - i].x + spacing), score);
    }

    if (rectsOverlap(DINO_X + 2, dinoY + 2, DINO_W - 4, DINO_H - 3,
                     obs[i].x + 1, obs[i].y + 1, obs[i].w - 2, obs[i].h - 2)) {
      hit = true;
    }
  }

  if (hit) {
    shakeUntilMs = nowMs + 220;
    spawnParticles(DINO_X + 5, dinoY + 6, 12, 70.0f, 0.45f);
  }

  int16_t ox, oy;
  getShakeOffset(nowMs, ox, oy);

  // Clouds
  for (int i = 0; i < 2; i++) {
    int16_t cx = static_cast<int16_t>(cloudX[i]) + ox;
    int16_t cy = (i == 0 ? 15 : 22) + oy;
    disp.drawHLine(cx, cy, 12);
    disp.drawHLine(cx + 3, cy - 2, 6);
  }

  // Horizon + scrolling pebbles
  disp.drawHLine(0, static_cast<int16_t>(FLOOR_Y) + oy, SCREEN_W);
  int16_t pebbleShift = static_cast<int16_t>(dist) % 24;
  for (int16_t x = -pebbleShift; x < SCREEN_W; x += 24) {
    disp.drawHLine(x + ox, static_cast<int16_t>(FLOOR_Y) + 3 + oy, 4);
    disp.drawPixel(x + 12 + ox, static_cast<int16_t>(FLOOR_Y) + 5 + oy);
  }

  // Obstacles
  for (int i = 0; i < 2; i++) {
    int16_t x = static_cast<int16_t>(obs[i].x) + ox;
    int16_t y = static_cast<int16_t>(obs[i].y) + oy;
    if (obs[i].kind == ObsKind::Bird) {
      bool flap = ((nowMs / 140) % 2) == 0;
      disp.drawBox(x + 2, y + 3, 7, 3);
      disp.drawLine(x, y + 4, x + 2, y + 3);
      disp.drawTriangle(x + 4, y + 3, x + 7, y + 3, x + 5, flap ? y : y + 6);
    } else {
      disp.drawBox(x + 2, y, 2, static_cast<int16_t>(obs[i].h));
      disp.drawBox(x, y + 3, 2, 4);
      disp.drawBox(x + 4, y + 2, 2, 4);
      if (obs[i].kind == ObsKind::DoubleCactus) {
        disp.drawBox(x + 7, y + 2, 2, static_cast<int16_t>(obs[i].h) - 2);
        disp.drawBox(x + 9, y + 4, 2, 3);
      }
    }
  }

  // Dino Sprite
  int16_t dx = static_cast<int16_t>(DINO_X) + ox;
  int16_t dy = static_cast<int16_t>(dinoY) + oy;
  disp.drawBox(dx + 4, dy, 6, 5);       // Head
  disp.drawBox(dx + 2, dy + 5, 6, 5);   // Torso
  disp.drawLine(dx, dy + 7, dx + 2, dy + 8);  // Tail
  disp.setDrawColor(0);
  disp.drawPixel(dx + 7, dy + 1);  // Eye
  disp.setDrawColor(1);

  bool stepAlt = ((nowMs / 95) % 2) == 0;
  if (!onGround) {
    disp.drawVLine(dx + 3, dy + 10, 3);
    disp.drawVLine(dx + 6, dy + 10, 3);
  } else if (stepAlt) {
    disp.drawVLine(dx + 3, dy + 10, 3);
    disp.drawVLine(dx + 6, dy + 10, 1);
  } else {
    disp.drawVLine(dx + 3, dy + 10, 1);
    disp.drawVLine(dx + 6, dy + 10, 3);
  }

  updateAndDrawParticles(disp, dtSec, ox, oy);

  // Score + Jump indicator
  disp.setFont(u8g2_font_5x7_tf);
  disp.setCursor(2, 8);
  disp.print(F("DINO"));
  disp.setCursor(96, 8);
  disp.print(F("S:"));
  disp.print(score);

  return {hit, score};
}

}  // namespace Dino

// ============================================================================
// Game 3: JETPACK DODGE
// ============================================================================
namespace Jetpack {

constexpr float BOT_X = 20.0f;
constexpr float BOT_W = 10.0f;
constexpr float BOT_H = 10.0f;
constexpr float TOP_LIMIT = 12.0f;
constexpr float BOT_LIMIT = 51.0f;

struct Hazard {
  float x = 0.0f;
  float y = 30.0f;
  float speed = 50.0f;
  uint8_t r = 4;
  bool isStar = false;
  bool active = true;
};

constexpr int NUM_HAZARDS = 5;
Hazard hazards[NUM_HAZARDS];
float botY = 30.0f;
float botVy = 0.0f;
float surviveTime = 0.0f;
uint32_t bonusScore = 0;

void spawnHazard(Hazard& h, float startX) {
  h.x = startX;
  h.y = random(15, 55);
  h.isStar = (random(0, 100) < 28);
  h.r = h.isStar ? 3 : random(4, 7);
  h.speed = random(42, 74) + min(26.0f, surviveTime * 0.9f);
  h.active = true;
}

void init() {
  botY = 30.0f;
  botVy = 0.0f;
  surviveTime = 0.0f;
  bonusScore = 0;
  for (int i = 0; i < NUM_HAZARDS; i++) {
    spawnHazard(hazards[i], 130.0f + i * 32.0f);
  }
}

GameStepResult step(U8G2& disp, const InputState& input, float dtSec, unsigned long nowMs) {
  surviveTime += dtSec;
  uint32_t score = static_cast<uint32_t>(surviveTime * 2.0f) + bonusScore;

  if (input.held) {
    botVy -= 360.0f * dtSec;
    if ((nowMs % 60) < 30) {
      spawnExhaustParticle(BOT_X, botY + 8.0f);
    }
  } else {
    botVy += 265.0f * dtSec;
  }

  botVy = constrain(botVy, -110.0f, 115.0f);
  botY += botVy * dtSec;
  if (botY < TOP_LIMIT) {
    botY = TOP_LIMIT;
    botVy = 0.0f;
  } else if (botY > BOT_LIMIT) {
    botY = BOT_LIMIT;
    botVy = 0.0f;
  }

  bool hit = false;
  for (int i = 0; i < NUM_HAZARDS; i++) {
    hazards[i].x -= hazards[i].speed * dtSec;
    if (hazards[i].x < -10.0f) {
      spawnHazard(hazards[i], 132.0f + random(0, 28));
    }

    if (hazards[i].active) {
      float cx = hazards[i].x;
      float cy = hazards[i].y;
      float r = hazards[i].r;
      if (rectsOverlap(BOT_X + 1, botY + 1, BOT_W - 2, BOT_H - 2,
                       cx - r + 1, cy - r + 1, r * 2 - 2, r * 2 - 2)) {
        if (hazards[i].isStar) {
          hazards[i].active = false;
          bonusScore += 5;
          spawnParticles(cx, cy, 8, 55.0f, 0.35f);
        } else {
          hit = true;
        }
      }
    }
  }

  if (hit) {
    shakeUntilMs = nowMs + 220;
    spawnParticles(BOT_X + 5, botY + 5, 14, 75.0f, 0.45f);
  }

  int16_t ox, oy;
  getShakeOffset(nowMs, ox, oy);

  // Top & Bottom laser rails
  disp.drawHLine(0, 10 + oy, SCREEN_W);
  disp.drawHLine(0, 62 + oy, SCREEN_W);

  // Hazards & Stars
  for (int i = 0; i < NUM_HAZARDS; i++) {
    if (!hazards[i].active) continue;
    int16_t hx = static_cast<int16_t>(hazards[i].x) + ox;
    int16_t hy = static_cast<int16_t>(hazards[i].y) + oy;
    if (hazards[i].isStar) {
      disp.drawLine(hx - 3, hy, hx + 3, hy);
      disp.drawLine(hx, hy - 3, hx, hy + 3);
      disp.drawPixel(hx - 1, hy - 1);
      disp.drawPixel(hx + 1, hy + 1);
    } else {
      disp.drawDisc(hx, hy, hazards[i].r);
      disp.setDrawColor(0);
      disp.drawPixel(hx - 1, hy - 1);
      disp.setDrawColor(1);
    }
  }

  // Astro-bot + Jetpack
  int16_t bx = static_cast<int16_t>(BOT_X) + ox;
  int16_t by = static_cast<int16_t>(botY) + oy;
  disp.drawBox(bx, by + 2, 2, 6);        // Jetpack tank
  disp.drawRBox(bx + 2, by, 8, 10, 2);   // Helmet/body
  disp.setDrawColor(0);
  disp.drawBox(bx + 6, by + 2, 3, 3);    // Visor
  disp.setDrawColor(1);
  if (input.held) {
    disp.drawTriangle(bx, by + 8, bx + 2, by + 8, bx + 1, by + 13);
  }

  updateAndDrawParticles(disp, dtSec, ox, oy);

  disp.setFont(u8g2_font_5x7_tf);
  disp.setCursor(2, 8);
  disp.print(F("JETPACK"));
  disp.setCursor(92, 8);
  disp.print(score);

  return {hit, score};
}

}  // namespace Jetpack

}  // namespace

const char* gameName(GameId id) {
  switch (id) {
    case GameId::FlappyBot:    return "FLAPPY BOT";
    case GameId::DinoRun:      return "DINO RUN";
    case GameId::JetpackDodge: return "JETPACK";
    default:                   return "ARCADE";
  }
}

const char* gameShortHint(GameId id) {
  switch (id) {
    case GameId::FlappyBot:    return "TAP TO FLAP";
    case GameId::DinoRun:      return "TAP JUMP / 2x";
    case GameId::JetpackDodge: return "HOLD TO FLY";
    default:                   return "";
  }
}

void drawGameMenuIcon(U8G2& disp, GameId id, int16_t x, int16_t y) {
  if (id == GameId::FlappyBot) {
    disp.drawRBox(x + 1, y + 1, 9, 7, 2);
    disp.drawLine(x + 10, y + 4, x + 11, y + 4);
    disp.setDrawColor(0);
    disp.drawPixel(x + 7, y + 3);
    disp.setDrawColor(1);
  } else if (id == GameId::DinoRun) {
    disp.drawBox(x + 4, y, 5, 4);
    disp.drawBox(x + 2, y + 4, 5, 4);
    disp.drawVLine(x + 3, y + 8, 2);
    disp.drawVLine(x + 6, y + 8, 2);
  } else {
    disp.drawBox(x + 1, y + 2, 2, 5);
    disp.drawRBox(x + 3, y + 1, 7, 8, 2);
    disp.drawTriangle(x + 1, y + 7, x + 3, y + 7, x + 2, y + 10);
  }
}

void startGame(GameId id) {
  clearEffects();
  switch (id) {
    case GameId::FlappyBot:    Flappy::init(); break;
    case GameId::DinoRun:      Dino::init(); break;
    case GameId::JetpackDodge: Jetpack::init(); break;
    default: break;
  }
}

GameStepResult updateAndRenderGame(
    U8G2& disp,
    GameId id,
    const InputState& input,
    float dtSec,
    unsigned long nowMs) {
  switch (id) {
    case GameId::FlappyBot:    return Flappy::step(disp, input, dtSec, nowMs);
    case GameId::DinoRun:      return Dino::step(disp, input, dtSec, nowMs);
    case GameId::JetpackDodge: return Jetpack::step(disp, input, dtSec, nowMs);
    default:                   return {false, 0};
  }
}
