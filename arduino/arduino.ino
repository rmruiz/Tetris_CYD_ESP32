#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Bluepad32.h>

// --- YOUR CYD SCREEN CONFIGURATION ---
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789  _panel_instance;
  lgfx::Bus_SPI       _bus_instance;
  lgfx::Light_PWM     _light_instance;
  lgfx::Touch_XPT2046 _touch_instance;

public:
  LGFX(void) {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host = HSPI_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read  = 16000000;
      cfg.pin_sclk = 14;
      cfg.pin_mosi = 13;
      cfg.pin_miso = 12;
      cfg.pin_dc   = 2;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs           = 15;
      cfg.pin_rst          = -1;
      cfg.panel_width      = 240; 
      cfg.panel_height     = 320;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.invert = false;
      cfg.rgb_order = false;
      _panel_instance.config(cfg);
    }
    {
      auto cfg = _light_instance.config();
      cfg.pin_bl = 21;
      cfg.freq   = 44100;
      cfg.pwm_channel = 7;
      _light_instance.config(cfg);
      _panel_instance.setLight(&_light_instance);
    }
    {
      auto cfg = _touch_instance.config();
      cfg.x_min      = 0;    
      cfg.x_max      = 240;  
      cfg.y_min      = 0;    
      cfg.y_max      = 320;  
      cfg.pin_int    = 36;    
      cfg.bus_shared = false; 
      cfg.offset_rotation = 0;
      cfg.spi_host = VSPI_HOST; 
      cfg.freq = 1000000;       
      cfg.pin_sclk = 25;
      cfg.pin_mosi = 32;
      cfg.pin_miso = 39;
      cfg.pin_cs   = 33;
      _touch_instance.config(cfg);
      _panel_instance.setTouch(&_touch_instance);
    }
    setPanel(&_panel_instance);
  }
};

LGFX tft;
ControllerPtr myController = nullptr;

// --- GRID SETTINGS ---
const int BLOCK_SIZE = 20; 
const int GRID_W = 240 / BLOCK_SIZE; // 12 columns
const int GRID_H = 320 / BLOCK_SIZE; // 16 rows

// --- PIECE STATE ---
// We start at X=5 (center), Y=1 (just off the top)
int gridX = 5;
int gridY = 1;
int rotState = 0; // 0, 1, 2, or 3 (Current rotation angle)

int oldX = gridX;
int oldY = gridY;
int oldRot = rotState;

// Define the 4 blocks of the L-piece relative to its center (0,0)
// This matrix handles the perfect rotation pivoting around the middle block
const int L_SHAPE[4][4][2] = {
    // 0 Degrees (Standard L)
    {{0, -1}, {0, 0}, {0, 1}, {1, 1}},
    // 90 Degrees Clockwise
    {{1, 0}, {0, 0}, {-1, 0}, {-1, 1}},
    // 180 Degrees Clockwise
    {{0, 1}, {0, 0}, {0, -1}, {-1, -1}},
    // 270 Degrees Clockwise
    {{-1, 0}, {0, 0}, {1, 0}, {1, -1}}
};

// --- TIMERS ---
unsigned long lastDropTime = 0;
unsigned long lastInputTime = 0;
const int DROP_INTERVAL = 2000; // Drops 1 block every 2000ms (1/2 block per second equivalent)
const int INPUT_COOLDOWN = 150; // Prevents buttons from moving the piece too fast

// --- HELPER FUNCTIONS ---

// Check if a move or rotation hits the walls or floor
bool isValidPosition(int testX, int testY, int testRot) {
    for (int i = 0; i < 4; i++) {
        int blockX = testX + L_SHAPE[testRot][i][0];
        int blockY = testY + L_SHAPE[testRot][i][1];

        // Check left, right, and bottom boundaries
        if (blockX < 0 || blockX >= GRID_W || blockY >= GRID_H) {
            return false;
        }
    }
    return true;
}

// Draw a single block
void drawBlock(int gx, int gy, uint32_t color) {
    int px = gx * BLOCK_SIZE;
    int py = gy * BLOCK_SIZE;
    
    if (color == TFT_BLACK) {
        tft.fillRect(px, py, BLOCK_SIZE, BLOCK_SIZE, TFT_BLACK);
    } else {
        tft.fillRect(px, py, BLOCK_SIZE, BLOCK_SIZE, color);
        tft.drawRect(px, py, BLOCK_SIZE, BLOCK_SIZE, TFT_LIGHTGREY); 
    }
}

// Draw the full piece based on current rotation
void drawPiece(int gx, int gy, int rot, uint32_t color) {
    for (int i = 0; i < 4; i++) {
        drawBlock(gx + L_SHAPE[rot][i][0], gy + L_SHAPE[rot][i][1], color);
    }
}

// --- BLUEPAD32 CALLBACKS ---
void onConnectedController(ControllerPtr ctl) {
    if (myController == nullptr) {
        Serial.println("Controller Connected!");
        myController = ctl;
    }
}

void onDisconnectedController(ControllerPtr ctl) {
    if (myController == ctl) {
        Serial.println("Controller Disconnected.");
        myController = nullptr;
    }
}

void setup() {
    Serial.begin(115200);
    
    tft.init();
    // Rotation set to 2 to flip it 180 degrees
    tft.setRotation(2); 
    tft.fillScreen(TFT_BLACK);

    Serial.printf("Initializing Bluetooth...\n");
    BP32.setup(&onConnectedController, &onDisconnectedController);

    drawPiece(gridX, gridY, rotState, TFT_ORANGE);
}

void loop() {
    BP32.update();
    unsigned long currentMillis = millis();

    // 1. Gravity (Falling Logic)
    if (currentMillis - lastDropTime > DROP_INTERVAL) {
        if (isValidPosition(gridX, gridY + 1, rotState)) {
            gridY++; // Move down 1 grid space
        }
        lastDropTime = currentMillis;
    }

    // 2. Controller Input
    if (myController && myController->isConnected()) {
        // Cooldown prevents hyper-fast sliding or spinning
        if (currentMillis - lastInputTime > INPUT_COOLDOWN) {
            bool inputProcessed = false;

            // Move Left
            if ((myController->dpad() & DPAD_LEFT) || myController->axisX() < -100) {
                if (isValidPosition(gridX - 1, gridY, rotState)) {
                    gridX--;
                    inputProcessed = true;
                }
            }
            // Move Right
            else if ((myController->dpad() & DPAD_RIGHT) || myController->axisX() > 100) {
                if (isValidPosition(gridX + 1, gridY, rotState)) {
                    gridX++;
                    inputProcessed = true;
                }
            }
            // Rotate Right (Clockwise - 'B' Button or R1)
            else if (myController->b() || myController->r1()) {
                int nextRot = (rotState + 1) % 4; // Cycle 0, 1, 2, 3
                if (isValidPosition(gridX, gridY, nextRot)) {
                    rotState = nextRot;
                    inputProcessed = true;
                }
            }
            // Rotate Left (Counter-Clockwise - 'A' Button or L1)
            else if (myController->a() || myController->l1()) {
                int nextRot = (rotState + 3) % 4; // Adding 3 is the same as -1 modulo 4
                if (isValidPosition(gridX, gridY, nextRot)) {
                    rotState = nextRot;
                    inputProcessed = true;
                }
            }

            if (inputProcessed) {
                lastInputTime = currentMillis;
            }
        }
    }

    // 3. Redraw Logic
    if (gridX != oldX || gridY != oldY || rotState != oldRot) {
        drawPiece(oldX, oldY, oldRot, TFT_BLACK);     // Erase old
        drawPiece(gridX, gridY, rotState, TFT_ORANGE); // Draw new
        
        oldX = gridX;
        oldY = gridY;
        oldRot = rotState;
    }

    delay(10); 
}