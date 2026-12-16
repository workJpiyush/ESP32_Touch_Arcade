# ESP32 One-Button Touch Arcade

Three playable mini-games running at ~35 FPS on a `128×64` `SH1106` OLED—controlled with just a single capacitive touch sensor (or over Serial)! High scores for each game are saved persistently to ESP32 flash via `Preferences`.

## Included Games
1. **Flappy Bot:** Tap to flap through scrolling pipes.
2. **Dino Run:** Tap to jump over oncoming obstacles.
3. **Jetpack Dodge:** Hold to thrust upward, release to descend, and dodge hazards.

## Wiring

| Component | Pin | ESP32 Pin |
| :--- | :--- | :--- |
| **OLED** | `VCC` | `3.3V` |
| **OLED** | `GND` | `GND` |
| **OLED** | `SDA` | `GPIO 21` |
| **OLED** | `SCL` | `GPIO 22` |
| **Touch Sensor** | `VCC` | `3.3V` |
| **Touch Sensor** | `GND` | `GND` |
| **Touch Sensor** | `DO` | `GPIO 27` |

## Library Dependencies
- `U8g2` (by olikraus)
- Built-in ESP32 library: `Preferences`

## Build & Upload

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 .
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 .
```

## Controls
- **Menu:** Tap (`GPIO 27`) to switch games; Hold (~0.55s) to start playing.
- **In-Game:** Tap or hold depending on the game.
- **Game Over:** Tap to retry immediately; Hold (~0.65s) to return to the menu.
