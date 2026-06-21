# Tetris_CYD_ESP32
A fully-featured, high-performance Tetris clone built specifically for the ESP32 Cheap Yellow Display (CYD). This project transforms a standard CYD into a standalone arcade console complete with Bluetooth gamepad support, persistent high scores, classic mechanics, and a non-blocking 8-bit soundtrack.

Developed with Google Gemini AI

## 🚀 Features
**Bluetooth Gamepad Support:** Seamlessly connect wireless controllers using the Bluepad32 library. The game features a custom "Connecting..." standby screen that automatically activates when a controller is disconnected.

**Classic Proportions & Ghost Piece:** Authentic 10x20 grid (16px blocks) with an integrated Ghost Piece (silhouette) to accurately preview drops and rotations without pixel shifting.

**Flicker-Free Rendering:** Highly optimized drawing logic. The screen updates statically, and a forceFullRedraw flag ensures instantaneous visual feedback during hard drops without any screen tearing or lag.

**Hardware High Score Persistence:** High scores are saved directly to the ESP32's Non-Volatile Storage (NVS). Your top score survives reboots and power cycles.

**Precise MIDI Soundtrack:** Plays the iconic Korobeiniki theme using a custom non-blocking audio engine. The music runs on precise millisecond timing extracted directly from MIDI data, allowing it to play perfectly in the background without interrupting gameplay loops.

**Color-Calibrated Hardware Profile:** Custom LovyanGFX configuration tailored specifically for the CYD's ST7789 display driver, bypassing standard 16-bit color padding issues with explicit 24-bit hex color mapping.

## 🏆 Scoring System
The scoring system mirrors the classic competitive ruleset, rewarding multi-line clears and aggressive drops. The base score is multiplied by (Level + 1).

### Base Line Clears (Level 0):

- Single (1 line): 40 points

- Double (2 lines): 100 points

- Triple (3 lines): 300 points

- Tetris (4 lines): 1,200 points

### Level Scaling:
Every 10 lines cleared advances the game to the next Level, increasing the drop speed. The score scales proportionally. For example, at Level 9, a Tetris awards 12,000 points (1200 x 10).

**Drop Bonuses:**

- Soft Drop: 1 point per grid cell descended continuously.

- Hard Drop: 2 points per grid cell descended instantly.

## 🧰 Hardware Requirements
- ESP32-2432S028R (Cheap Yellow Display - CYD): 2.8" TFT Touch screen with the ST7789 driver.

- Bluetooth Gamepad: Any standard Bluetooth controller compatible with Bluepad32 (PS4, PS5, Xbox One/Series, Switch Pro, etc.).

- Speaker: A standard passive buzzer or an 8-ohm speaker.

> Warning: If using an 8-ohm speaker, you must wire a resistor (100Ω to 220Ω) in series between GPIO 26 and the speaker to prevent drawing too much current and damaging the ESP32.

## ⚙️ Arduino IDE Setup
To compile and upload this project, your Arduino IDE must be configured with the correct ESP32 core and libraries.

1. Install the ESP32 Board Core
- Open Arduino IDE and go to File > Preferences.

    In the "Additional Boards Manager URLs" field, paste:
    https://dl.espressif.com/dl/package_esp32_index.json

- Go to Tools > Board > Boards Manager...

- Search for esp32 by Espressif Systems and click Install.

2. Install Required Libraries
- Go to Sketch > Include Library > Manage Libraries... and search for/install the following:

    LovyanGFX (by lovyan03) - Handles the custom display drivers and high-speed rendering.

    Bluepad32 for ESP32 (by Ricardo Quesada) - Handles Bluetooth gamepad connections.

> Note: Preferences.h is built into the ESP32 core and does not need to be downloaded separately.

3. Board Settings
Select the following settings under the Tools menu before uploading:

- Board: ESP32 Dev Module

- Upload Speed: 460800

- CPU Frequency: 240MHz (WiFi/BT)

- Core Debug Level: None

4. Compile & Upload
- Connect your CYD to your computer via USB.

- Select the correct COM port under Tools > Port.

- Click Upload.

- Once uploaded, the screen will display the "Connecting..." screen alongside an RGB test pattern to verify display calibration. Put your gamepad into Bluetooth pairing mode, and it will connect automatically. Press (A) to start!
