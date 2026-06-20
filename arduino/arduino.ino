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
      // Dimensions kept original here; rotation handles the flip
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

// --- NEW ORIENTATION & PIECE SETTINGS ---
// Swapped dimensions for Portrait orientation
const int SCREEN_WIDTH = 240;
const int SCREEN_HEIGHT = 320;

const int BLOCK_SIZE = 20; 
int speed = 4; // Movement speed per frame

// Top-left anchor point for the Tetris piece
int pieceX = SCREEN_WIDTH / 2 - BLOCK_SIZE;
int pieceY = SCREEN_HEIGHT / 2 - (BLOCK_SIZE * 3) / 2;
int oldX = pieceX;
int oldY = pieceY;

// Let's start with classic Tetris Orange for the L-piece!
uint32_t pieceColor = TFT_ORANGE;
uint32_t oldColor = TFT_ORANGE;

// --- Helper Function to draw individual blocks ---
void drawBlock(int x, int y, uint32_t color) {
    if (color == TFT_BLACK) {
        // Erase mode: draw pure black
        tft.fillRect(x, y, BLOCK_SIZE, BLOCK_SIZE, TFT_BLACK);
    } else {
        // Draw colored block with a grey border to look like Tetris
        tft.fillRect(x, y, BLOCK_SIZE, BLOCK_SIZE, color);
        tft.drawRect(x, y, BLOCK_SIZE, BLOCK_SIZE, TFT_LIGHTGREY); 
    }
}

// --- Helper Function to draw the whole "L" Piece ---
// Shape layout (Anchor at x, y):
// [ ]
// [ ]
// [ ][ ]
void drawLPiece(int x, int y, uint32_t color) {
    drawBlock(x, y, color);                               // Top block
    drawBlock(x, y + BLOCK_SIZE, color);                  // Middle block
    drawBlock(x, y + (2 * BLOCK_SIZE), color);            // Bottom left block
    drawBlock(x + BLOCK_SIZE, y + (2 * BLOCK_SIZE), color); // Bottom right block
}

// --- Bluepad32 Callbacks ---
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
    // Changed rotation to 0 for Portrait mode
    tft.setRotation(0); 
    tft.fillScreen(TFT_BLACK);

    Serial.printf("Initializing Bluetooth...\n");
    BP32.setup(&onConnectedController, &onDisconnectedController);

    // Draw the initial piece
    drawLPiece(pieceX, pieceY, pieceColor);
}

void loop() {
    BP32.update();

    if (myController && myController->isConnected()) {
        
        // 1. Handle Movement
        if (myController->dpad() & DPAD_UP)    pieceY -= speed;
        if (myController->dpad() & DPAD_DOWN)  pieceY += speed;
        if (myController->dpad() & DPAD_LEFT)  pieceX -= speed;
        if (myController->dpad() & DPAD_RIGHT) pieceX += speed;

        if (myController->axisY() < -100) pieceY -= speed;
        if (myController->axisY() > 100)  pieceY += speed;
        if (myController->axisX() < -100) pieceX -= speed;
        if (myController->axisX() > 100)  pieceX += speed;

        // 2. Keep the piece within the screen boundaries
        // The 'L' piece is 2 blocks wide and 3 blocks high
        int max_X = SCREEN_WIDTH - (BLOCK_SIZE * 2);
        int max_Y = SCREEN_HEIGHT - (BLOCK_SIZE * 3);
        
        pieceX = constrain(pieceX, 0, max_X);
        pieceY = constrain(pieceY, 0, max_Y);

        // 3. Handle Color Changes
        if (myController->a()) pieceColor = TFT_RED;
        if (myController->b()) pieceColor = TFT_GREEN;
        if (myController->x()) pieceColor = TFT_BLUE;
        if (myController->y()) pieceColor = TFT_YELLOW;
        if (myController->l1() || myController->r1()) pieceColor = TFT_ORANGE;

        // 4. Redraw only if moved or color changed
        if (pieceX != oldX || pieceY != oldY || pieceColor != oldColor) {
            
            // Erase the old piece by painting it black
            drawLPiece(oldX, oldY, TFT_BLACK);
            
            // Draw the new piece
            drawLPiece(pieceX, pieceY, pieceColor);
            
            // Update previous states
            oldX = pieceX;
            oldY = pieceY;
            oldColor = pieceColor;
        }
    }

    delay(15); 
}