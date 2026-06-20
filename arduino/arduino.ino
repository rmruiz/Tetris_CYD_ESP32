#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Bluepad32.h>

// --- CONFIGURACIÓN DE TU PANTALLA CYD ---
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

// --- AJUSTES DE LA CUADRÍCULA ---
const int BLOCK_SIZE = 20; 
const int GRID_W = 240 / BLOCK_SIZE; // 12 columnas
const int GRID_H = 320 / BLOCK_SIZE; // 16 filas

// --- DEFINICIÓN DE LOS 7 TETROMINÓS ---
// [Pieza][Rotación][Bloque][x o y]
// Centro de pivote es {0,0}
const int SHAPES[7][4][4][2] = {
    // 0: I (Línea)
    { {{-1,0}, {0,0}, {1,0}, {2,0}}, {{0,-1}, {0,0}, {0,1}, {0,2}}, {{-1,0}, {0,0}, {1,0}, {2,0}}, {{0,-1}, {0,0}, {0,1}, {0,2}} },
    // 1: J (L invertida hacia la izquierda)
    { {{-1,-1}, {-1,0}, {0,0}, {1,0}}, {{1,-1}, {0,-1}, {0,0}, {0,1}}, {{-1,0}, {0,0}, {1,0}, {1,1}}, {{0,-1}, {0,0}, {0,1}, {-1,1}} },
    // 2: L (L normal)
    { {{1,-1}, {-1,0}, {0,0}, {1,0}}, {{0,-1}, {0,0}, {0,1}, {1,1}}, {{-1,0}, {0,0}, {1,0}, {-1,1}}, {{-1,-1}, {0,-1}, {0,0}, {0,1}} },
    // 3: O (Cuadrado 2x2) - Sus 4 rotaciones son idénticas
    { {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}}, {{0,0}, {1,0}, {0,1}, {1,1}} },
    // 4: S (Forma de S)
    { {{0,-1}, {1,-1}, {-1,0}, {0,0}}, {{0,-1}, {0,0}, {1,0}, {1,1}}, {{0,-1}, {1,-1}, {-1,0}, {0,0}}, {{0,-1}, {0,0}, {1,0}, {1,1}} },
    // 5: T (T corta)
    { {{0,-1}, {-1,0}, {0,0}, {1,0}}, {{0,-1}, {0,0}, {1,0}, {0,1}}, {{-1,0}, {0,0}, {1,0}, {0,1}}, {{0,-1}, {-1,0}, {0,0}, {0,1}} },
    // 6: Z (Forma de Z - S invertida)
    { {{-1,-1}, {0,-1}, {0,0}, {1,0}}, {{1,-1}, {0,0}, {1,0}, {0,1}}, {{-1,-1}, {0,-1}, {0,0}, {1,0}}, {{1,-1}, {0,0}, {1,0}, {0,1}} }
};

// Colores clásicos de Tetris para cada pieza
const uint32_t SHAPE_COLORS[7] = {
    TFT_CYAN, TFT_BLUE, TFT_ORANGE, TFT_YELLOW, TFT_GREEN, TFT_PURPLE, TFT_RED
};

// --- ESTADO DE LA PIEZA ACTUAL ---
int currentPiece = 0;
int gridX = 5;
int gridY = 1;
int rotState = 0; 

int oldX = gridX;
int oldY = gridY;
int oldRot = rotState;
int oldPiece = currentPiece;

// --- TEMPORIZADORES ---
unsigned long lastDropTime = 0;
unsigned long lastInputTime = 0;
const int DROP_INTERVAL = 2000; 
const int INPUT_COOLDOWN = 150; 

// --- FUNCIONES AUXILIARES ---

// Función para invocar una nueva pieza aleatoria en la parte superior
void spawnPiece() {
    gridX = 5;
    gridY = 1;
    rotState = 0;
    // Selecciona una pieza al azar del 0 al 6 usando el RNG por hardware del ESP32
    currentPiece = esp_random() % 7; 
}

// Verifica si un movimiento o rotación golpea las paredes o el fondo
bool isValidPosition(int testX, int testY, int testRot, int pieceType) {
    for (int i = 0; i < 4; i++) {
        int blockX = testX + SHAPES[pieceType][testRot][i][0];
        int blockY = testY + SHAPES[pieceType][testRot][i][1];

        // Verificar límites izquierdo, derecho y fondo
        if (blockX < 0 || blockX >= GRID_W || blockY >= GRID_H) {
            return false;
        }
    }
    return true;
}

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

// --- CALLBACKS DE BLUEPAD32 ---
void onConnectedController(ControllerPtr ctl) {
    if (myController == nullptr) {
        Serial.println("Controlador Conectado!");
        myController = ctl;
    }
}

void onDisconnectedController(ControllerPtr ctl) {
    if (myController == ctl) {
        Serial.println("Controlador Desconectado.");
        myController = nullptr;
    }
}

void setup() {
    Serial.begin(115200);
    
    tft.init();
    tft.setRotation(2); // 180 grados
    tft.fillScreen(TFT_BLACK);

    Serial.printf("Inicializando Bluetooth...\n");
    BP32.setup(&onConnectedController, &onDisconnectedController);

    // Aparece la primera pieza aleatoria
    spawnPiece();
    oldPiece = currentPiece;
    
    drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]);
}

void loop() {
    BP32.update();
    unsigned long currentMillis = millis();

    // 1. Gravedad (Lógica de caída)
    if (currentMillis - lastDropTime > DROP_INTERVAL) {
        if (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) {
            gridY++; 
        } else {
            // Si golpea el fondo, borra la pieza actual y genera una nueva arriba
            drawPiece(gridX, gridY, rotState, currentPiece, TFT_BLACK);
            spawnPiece();
        }
        lastDropTime = currentMillis;
    }

    // 2. Entrada del Controlador
    if (myController && myController->isConnected()) {
        if (currentMillis - lastInputTime > INPUT_COOLDOWN) {
            bool inputProcessed = false;

            // Mover Izquierda
            if ((myController->dpad() & DPAD_LEFT) || myController->axisX() < -100) {
                if (isValidPosition(gridX - 1, gridY, rotState, currentPiece)) {
                    gridX--;
                    inputProcessed = true;
                }
            }
            // Mover Derecha
            else if ((myController->dpad() & DPAD_RIGHT) || myController->axisX() > 100) {
                if (isValidPosition(gridX + 1, gridY, rotState, currentPiece)) {
                    gridX++;
                    inputProcessed = true;
                }
            }
            // Rotar a la Derecha (Reloj)
            else if (myController->b() || myController->r1()) {
                int nextRot = (rotState + 1) % 4; 
                if (isValidPosition(gridX, gridY, nextRot, currentPiece)) {
                    rotState = nextRot;
                    inputProcessed = true;
                }
            }
            // Rotar a la Izquierda (Contra-reloj)
            else if (myController->a() || myController->l1()) {
                int nextRot = (rotState + 3) % 4; 
                if (isValidPosition(gridX, gridY, nextRot, currentPiece)) {
                    rotState = nextRot;
                    inputProcessed = true;
                }
            }

            if (inputProcessed) {
                lastInputTime = currentMillis;
            }
        }
    }

    // 3. Lógica de Redibujado
    if (gridX != oldX || gridY != oldY || rotState != oldRot || currentPiece != oldPiece) {
        
        drawPiece(oldX, oldY, oldRot, oldPiece, TFT_BLACK);                   // Borrar la vieja
        drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]); // Dibujar la nueva
        
        oldX = gridX;
        oldY = gridY;
        oldRot = rotState;
        oldPiece = currentPiece;
    }

    delay(10); 
}