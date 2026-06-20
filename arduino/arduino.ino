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

// Initialize the LovyanGFX display
LGFX tft;

// Pointer to store the connected Bluetooth controller
ControllerPtr myController = nullptr;

// Screen dimensions (Landscape)
const int SCREEN_WIDTH = 320;
const int SCREEN_HEIGHT = 240;

// Circle properties
int radius = 15;
int circleX = SCREEN_WIDTH / 2;
int circleY = SCREEN_HEIGHT / 2;
int oldX = circleX;
int oldY = circleY;
int speed = 4; // Movement speed per frame

// LovyanGFX uses standard TFT_ color macros automatically
uint32_t circleColor = TFT_WHITE;
uint32_t oldColor = TFT_WHITE;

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
    
    // Initialize Display
    tft.init();
    tft.setRotation(1); // Set to Landscape
    tft.fillScreen(TFT_BLACK);

    // Initialize Bluepad32
    Serial.printf("Initializing Bluetooth...\n");
    BP32.setup(&onConnectedController, &onDisconnectedController);

    // Draw the initial circle
    tft.fillCircle(circleX, circleY, radius, circleColor);
}

void loop() {
    // Fetch latest data from the Bluetooth gamepad
    BP32.update();

    if (myController && myController->isConnected()) {
        
        // 1. Handle Movement (D-PAD)
        if (myController->dpad() & DPAD_UP)    circleY -= speed;
        if (myController->dpad() & DPAD_DOWN)  circleY += speed;
        if (myController->dpad() & DPAD_LEFT)  circleX -= speed;
        if (myController->dpad() & DPAD_RIGHT) circleX += speed;

        // 2. Handle Movement (Analog Stick - just in case the Arcade Stick maps to it)
        if (myController->axisY() < -100) circleY -= speed;
        if (myController->axisY() > 100)  circleY += speed;
        if (myController->axisX() < -100) circleX -= speed;
        if (myController->axisX() > 100)  circleX += speed;

        // 3. Keep the circle within the screen boundaries
        circleX = constrain(circleX, radius, SCREEN_WIDTH - radius);
        circleY = constrain(circleY, radius, SCREEN_HEIGHT - radius);

        // 4. Handle Color Changes (A, B, X, Y buttons)
        if (myController->a()) circleColor = TFT_RED;
        if (myController->b()) circleColor = TFT_GREEN;
        if (myController->x()) circleColor = TFT_BLUE;
        if (myController->y()) circleColor = TFT_YELLOW;
        
        // Shoulder buttons return it to White
        if (myController->l1() || myController->r1()) circleColor = TFT_WHITE;

        // 5. Redraw only if the circle has moved or changed color
        if (circleX != oldX || circleY != oldY || circleColor != oldColor) {
            
            // Erase the old circle
            tft.fillCircle(oldX, oldY, radius, TFT_BLACK);
            
            // Draw the new circle
            tft.fillCircle(circleX, circleY, radius, circleColor);
            
            // Update previous states
            oldX = circleX;
            oldY = circleY;
            oldColor = circleColor;
        }
    }

    // Small delay for stability
    delay(15); 
}