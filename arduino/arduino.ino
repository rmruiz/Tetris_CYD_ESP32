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
      cfg.invert = true;       // <-- FIXED INVERT
      cfg.rgb_order = false;   // <-- FIXED RGB ORDER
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

// --- GAME STATES ---
enum GameState {
    CONNECTING,
    PRESS_START,
    PLAYING,
    GAME_OVER
};
GameState currentState = CONNECTING;

// --- GRID SETTINGS ---
const int BLOCK_SIZE = 20; 
const int GRID_W = 240 / BLOCK_SIZE; 
const int GRID_H = 320 / BLOCK_SIZE; 

// --- BOARD MATRIX ---
uint32_t board[GRID_W][GRID_H] = {0}; 

// --- TETROMINOS ---
const int SHAPES[7][4][4][2] = {
    { {{-1,0}, {0,0}, {1,0}, {2,0}}, {{0,-1}, {0,0}, {0,1}, {0,2}}, {{-1,0}, {0,0}, {1,0}, {2,0}}, {{0,-1}, {0,0}, {0,1}, {0,2}} },
    { {{-1,-1}, {-1,0}, {0,0}, {1,0}}, {{1,-1}, {0,-1}, {0,0}, {0,1}}, {{-1,0}, {0,0}, {1,0}, {1,1}}, {{0,-1}, {0,0}, {0,1}, {-1,1}} },
    { {{1,-1}, {-1,0}, {0,0}, {1,0}}, {{0,-1}, {0,0}, {0,1}, {1,1}}, {{-1,0}, {0,0}, {1,0}, {-1,1}}, {{-1,-1}, {0,-1}, {0,0}, {0,1}} },
    { {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}} },
    { {{0,-1}, {1,-1}, {-1,0}, {0,0}}, {{0,-1}, {0,0}, {1,0}, {1,1}}, {{0,-1}, {1,-1}, {-1,0}, {0,0}}, {{0,-1}, {0,0}, {1,0}, {1,1}} },
    { {{0,-1}, {-1,0}, {0,0}, {1,0}}, {{0,-1}, {0,0}, {1,0}, {0,1}}, {{-1,0}, {0,0}, {1,0}, {0,1}}, {{0,-1}, {-1,0}, {0,0}, {0,1}} },
    { {{-1,-1}, {0,-1}, {0,0}, {1,0}}, {{1,-1}, {0,0}, {1,0}, {0,1}}, {{-1,-1}, {0,-1}, {0,0}, {1,0}}, {{1,-1}, {0,0}, {1,0}, {0,1}} }
};

const uint32_t SHAPE_COLORS[7] = {
    TFT_CYAN, TFT_BLUE, TFT_ORANGE, TFT_YELLOW, TFT_GREEN, TFT_PURPLE, TFT_RED
};

// --- PIECE STATE ---
int currentPiece = 0;
int gridX = 5;
int gridY = 1;
int rotState = 0; 
int oldX = gridX;
int oldY = gridY;
int oldRot = rotState;
int oldPiece = currentPiece;

// --- TIMERS ---
unsigned long lastDropTime = 0;
unsigned long lastInputTime = 0;
const int DROP_INTERVAL = 1000; 
const int INPUT_COOLDOWN = 120; // Slightly faster for smoother soft drops

// --- HELPER FUNCTIONS ---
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

void drawPiece(int gx, int gy, int rot, int pieceType, uint32_t color) {
    for (int i = 0; i < 4; i++) {
        drawBlock(gx + SHAPES[pieceType][rot][i][0], gy + SHAPES[pieceType][rot][i][1], color);
    }
}

bool isValidPosition(int testX, int testY, int testRot, int pieceType) {
    for (int i = 0; i < 4; i++) {
        int blockX = testX + SHAPES[pieceType][testRot][i][0];
        int blockY = testY + SHAPES[pieceType][testRot][i][1];

        if (blockX < 0 || blockX >= GRID_W || blockY >= GRID_H) return false;
        if (blockY >= 0 && board[blockX][blockY] != TFT_BLACK) return false;
    }
    return true;
}

void lockPiece() {
    for (int i = 0; i < 4; i++) {
        int blockX = gridX + SHAPES[currentPiece][rotState][i][0];
        int blockY = gridY + SHAPES[currentPiece][rotState][i][1];
        
        if (blockX >= 0 && blockX < GRID_W && blockY >= 0 && blockY < GRID_H) {
            board[blockX][blockY] = SHAPE_COLORS[currentPiece];
        }
    }
}

void spawnPiece() {
    gridX = 5;
    gridY = 1;
    rotState = 0;
    currentPiece = esp_random() % 7; 
    
    oldX = gridX;
    oldY = gridY;
    oldRot = rotState;
    oldPiece = currentPiece;
    
    if (!isValidPosition(gridX, gridY, rotState, currentPiece)) {
        currentState = GAME_OVER;
        tft.setTextDatum(textdatum_t::middle_center);
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.drawString("GAME OVER", 120, 160);
    } else {
        drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]);
    }
}

void resetGame() {
    for(int x = 0; x < GRID_W; x++) {
        for(int y = 0; y < GRID_H; y++) {
            board[x][y] = TFT_BLACK;
        }
    }
    tft.fillScreen(TFT_BLACK);
    spawnPiece();
}

// --- BLUEPAD32 CALLBACKS ---
void onConnectedController(ControllerPtr ctl) {
    if (myController == nullptr) {
        myController = ctl;
    }
}

void onDisconnectedController(ControllerPtr ctl) {
    if (myController == ctl) {
        myController = nullptr;
        currentState = CONNECTING; 
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString("Connecting...", 120, 160);
    }
}

void setup() {
    Serial.begin(115200);
    
    tft.init();
    tft.setRotation(2); 
    tft.fillScreen(TFT_BLACK);

    tft.setTextSize(2);
    tft.setTextDatum(textdatum_t::middle_center);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    
    tft.drawString("Connecting...", 120, 160);

    BP32.setup(&onConnectedController, &onDisconnectedController);
}

void loop() {
    BP32.update();
    unsigned long currentMillis = millis();

    if (currentState == CONNECTING) {
        if (myController && myController->isConnected()) {
            currentState = PRESS_START;
            tft.fillScreen(TFT_BLACK);
            tft.setTextColor(TFT_GREEN, TFT_BLACK);
            tft.drawString("Connected!", 120, 140);
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.drawString("Press (A)", 120, 180);
        }
    } 
    
    else if (currentState == PRESS_START) {
        if (myController && myController->a()) {
            currentState = PLAYING;
            resetGame();
        }
    } 
    
    else if (currentState == GAME_OVER) {
        if (myController && myController->a()) {
            currentState = PLAYING;
            resetGame();
        }
    } 
    
    else if (currentState == PLAYING) {
        // 1. Gravity
        if (currentMillis - lastDropTime > DROP_INTERVAL) {
            if (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) {
                gridY++; 
            } else {
                lockPiece();   
                spawnPiece();  
            }
            lastDropTime = currentMillis;
        }

        // 2. Input Controls
        if (myController && myController->isConnected()) {
            if (currentMillis - lastInputTime > INPUT_COOLDOWN) {
                bool inputProcessed = false;

                // Move Left
                if ((myController->dpad() & DPAD_LEFT) || myController->axisX() < -100) {
                    if (isValidPosition(gridX - 1, gridY, rotState, currentPiece)) { gridX--; inputProcessed = true; }
                }
                // Move Right
                else if ((myController->dpad() & DPAD_RIGHT) || myController->axisX() > 100) {
                    if (isValidPosition(gridX + 1, gridY, rotState, currentPiece)) { gridX++; inputProcessed = true; }
                }
                // Hard Drop (UP or Y button)
                else if ((myController->dpad() & DPAD_UP) || myController->axisY() < -100 || myController->y()) {
                    drawPiece(oldX, oldY, oldRot, oldPiece, TFT_BLACK); // Instantly erase top
                    while (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) {
                        gridY++; // Calculate floor
                    }
                    drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]); // Draw on floor
                    lockPiece();
                    spawnPiece();
                    inputProcessed = true;
                    lastDropTime = currentMillis; // Reset gravity
                }
                // Soft Drop (DOWN)
                else if ((myController->dpad() & DPAD_DOWN) || myController->axisY() > 100) {
                    if (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) { 
                        gridY++; 
                        inputProcessed = true; 
                        lastDropTime = currentMillis; // Reset gravity to prevent double drops
                    }
                }
                // Rotate Right
                else if (myController->b() || myController->r1()) {
                    int nextRot = (rotState + 1) % 4; 
                    if (isValidPosition(gridX, gridY, nextRot, currentPiece)) { rotState = nextRot; inputProcessed = true; }
                }
                // Rotate Left
                else if (myController->a() || myController->l1()) {
                    int nextRot = (rotState + 3) % 4; 
                    if (isValidPosition(gridX, gridY, nextRot, currentPiece)) { rotState = nextRot; inputProcessed = true; }
                }

                if (inputProcessed) lastInputTime = currentMillis;
            }
        }

        // 3. Screen Redraw
        if (currentState == PLAYING && (gridX != oldX || gridY != oldY || rotState != oldRot || currentPiece != oldPiece)) {
            
            drawPiece(oldX, oldY, oldRot, oldPiece, TFT_BLACK);                   
            drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]); 
            
            oldX = gridX;
            oldY = gridY;
            oldRot = rotState;
            oldPiece = currentPiece;
        }
    }

    delay(10); 
}