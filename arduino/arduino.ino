#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Bluepad32.h>
#include <Preferences.h> 

// --- AUDIO CONFIGURATION ---
const int SPEAKER_PIN = 26; 

// Frequencies for your exact MIDI notes
#define NOTE_B3  247
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_G4S 415
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_D5  587
#define NOTE_E5  659
#define NOTE_F5  698
#define NOTE_G5  784
#define NOTE_G5S 831
#define NOTE_A5  880

// Custom Struct to hold your precise MIDI data
struct MidiNote {
  int freq;
  unsigned long startTime; // in ms
  unsigned long duration;  // in ms
};

// Your extracted monophonic melody line
const MidiNote midiTrack[] = {
  {NOTE_E5, 5, 509},     {NOTE_B4, 515, 231},   {NOTE_C5, 761, 234},   {NOTE_D5, 1010, 503},
  {NOTE_C5, 1513, 238},  {NOTE_B4, 1767, 241},  {NOTE_A4, 2027, 518},  {NOTE_A4, 2545, 231},
  {NOTE_C5, 2791, 234},  {NOTE_E5, 3040, 495},  {NOTE_D5, 3536, 231},  {NOTE_C5, 3783, 232},
  {NOTE_B4, 4032, 512},  {NOTE_B4, 4545, 231},  {NOTE_C5, 4791, 234},  {NOTE_D5, 5040, 495},
  {NOTE_E5, 5536, 494},  {NOTE_C5, 6032, 512},  {NOTE_A4, 6545, 495},  {NOTE_A4, 7040, 495},
  // Bass walkdown
  {NOTE_B3, 7536, 216},  {NOTE_C4, 7783, 217},  {NOTE_D4, 8297, 263},
  // Melody resumes
  {NOTE_D5, 8545, 495},  {NOTE_F5, 9040, 234},  {NOTE_A5, 9289, 478},  {NOTE_G5, 10032, 250},
  {NOTE_F5, 10297, 233}, {NOTE_E5, 10545, 991}, {NOTE_C5, 11536, 231}, {NOTE_E5, 11783, 762},
  {NOTE_D5, 12545, 235}, {NOTE_C5, 12791, 234}, {NOTE_B4, 13040, 740}, {NOTE_C5, 13783, 232},
  {NOTE_D5, 14032, 498}, {NOTE_E5, 14545, 495}, {NOTE_C5, 15040, 495}, {NOTE_A4, 15536, 494},
  {NOTE_A4, 16032, 512}, 
  // Slow section
  {NOTE_E5, 18032, 1008},{NOTE_C5, 19040, 989}, {NOTE_D5, 20032, 1008},{NOTE_B4, 21040, 989},
  {NOTE_C5, 22032, 1008},{NOTE_A4, 23040, 989}, {NOTE_G4S, 24032, 1008},{NOTE_B4, 25040, 989},
  {NOTE_E5, 26032, 1008},{NOTE_C5, 27040, 989}, {NOTE_D5, 28032, 1008},{NOTE_B4, 29040, 989},
  {NOTE_C5, 30032, 512}, {NOTE_E5, 30545, 495}, {NOTE_A5, 31040, 989}, {NOTE_G5S, 32032, 1998}
};

const int totalMidiNotes = sizeof(midiTrack) / sizeof(midiTrack[0]);
const unsigned long TRACK_DURATION_MS = 34500; // Time before the track loops
unsigned long trackStartTime = 0;
int currentMidiNote = 0;

// --- EXPLICIT 24-BIT COLORS ---
#define C_BLACK  0x000000U
#define C_WHITE  0xFFFFFFU
#define C_GREY   0x555555U
#define C_DARK   0x222222U
#define C_RED    0xFF0000U
#define C_GREEN  0x00FF00U
#define C_YELLOW 0xFFFF00U  
#define C_CYAN   0x00FFFFU  
#define C_ORANGE 0xFFA500U  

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
Preferences preferences; 

// --- GAME STATES ---
enum GameState {
    CONNECTING,
    PRESS_START,
    PLAYING,
    GAME_OVER
};
GameState currentState = CONNECTING;

// --- GAME STATS & SETTINGS ---
uint32_t gameScore = 0;
uint32_t highScore = 0; 
uint32_t gameLevel = 0;
uint32_t gameLines = 0;
int dropSpeed = 1000; 

// --- GRID SETTINGS ---
const int BLOCK_SIZE = 16; 
const int GRID_W = 10;     
const int GRID_H = 20;     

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
    0x00FFFFU, // Cyan (I)
    0x0000FFU, // Blue (J)
    0xFFA500U, // Orange (L)
    0xFFFF00U, // Yellow (O)
    0x00FF00U, // Green (S)
    0xFF00FFU, // Magenta (T) 
    0xFF0000U  // Red (Z)
};

// --- PIECE STATE ---
int currentPiece = 0;
int nextPiece = 0; 
int gridX = 4; 
int gridY = 0;
int rotState = 0; 
int oldX = gridX;
int oldY = gridY;
int oldRot = rotState;
int oldPiece = currentPiece;

// --- RENDER FLAGS & TIMERS ---
bool forceFullRedraw = false; 
unsigned long lastDropTime = 0;
unsigned long lastInputTime = 0;
const int INPUT_COOLDOWN = 140; 

// --- BUTTON STATE TRACKING ---
bool prevBtnA = false, prevBtnB = false, prevBtnY = false, prevBtnL1 = false, prevBtnR1 = false;
bool prevUp = false, prevDown = false, prevLeft = false, prevRight = false;

// --- EXACT MIDI AUDIO ENGINE ---
void playBackgroundMusic() {
    if (currentState != PLAYING) {
        noTone(SPEAKER_PIN);
        return;
    }

    unsigned long currentMillis = millis();
    unsigned long trackElapsed = currentMillis - trackStartTime;

    // Loop track when it ends
    if (trackElapsed > TRACK_DURATION_MS) {
        trackStartTime = currentMillis;
        trackElapsed = 0;
        currentMidiNote = 0;
    }

    // Play the note exactly when your dataset dictates
    if (currentMidiNote < totalMidiNotes && trackElapsed >= midiTrack[currentMidiNote].startTime) {
        tone(SPEAKER_PIN, midiTrack[currentMidiNote].freq, midiTrack[currentMidiNote].duration);
        currentMidiNote++;
    }
}

// --- HELPER FUNCTIONS ---

void drawUI() {
    tft.fillRect(160, 0, 80, 320, C_DARK);
    tft.drawLine(160, 0, 160, 320, C_WHITE);
    tft.setTextSize(1);
    tft.setTextDatum(textdatum_t::top_center); 
    
    tft.setTextColor(C_YELLOW, C_DARK);
    tft.drawString("SCORE", 200, 10);
    tft.setTextColor(C_WHITE, C_DARK);
    tft.drawNumber(gameScore, 200, 25);

    tft.setTextColor(C_RED, C_DARK);
    tft.drawString("HI-SCORE", 200, 50);
    tft.setTextColor(C_WHITE, C_DARK);
    tft.drawNumber(highScore, 200, 65);
    
    tft.setTextColor(C_GREEN, C_DARK);
    tft.drawString("LEVEL", 200, 100);
    tft.setTextColor(C_WHITE, C_DARK);
    tft.drawNumber(gameLevel, 200, 115);
    
    tft.setTextColor(C_CYAN, C_DARK);
    tft.drawString("LINES", 200, 150);
    tft.setTextColor(C_WHITE, C_DARK);
    tft.drawNumber(gameLines, 200, 165);

    tft.setTextColor(C_ORANGE, C_DARK);
    tft.drawString("NEXT", 200, 210);
    
    int offsetX = 200; 
    int offsetY = 250; 
    
    if (nextPiece == 0 || nextPiece == 3) offsetX = 190;

    for (int i = 0; i < 4; i++) {
        int px = offsetX + (SHAPES[nextPiece][0][i][0] * 10); 
        int py = offsetY + (SHAPES[nextPiece][0][i][1] * 10);
        tft.fillRect(px, py, 10, 10, SHAPE_COLORS[nextPiece]);
        tft.drawRect(px, py, 10, 10, C_GREY);
    }
}

void drawConnectingScreen() {
    tft.fillScreen(C_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(textdatum_t::middle_center);
    tft.setTextColor(C_WHITE, C_BLACK);
    tft.drawString("Connecting...", 120, 30);
    
    int startY = 80;   
    int spacing = 30;  
    const char* colorNames[7] = {"CYAN", "BLUE", "ORANGE", "YELLOW", "GREEN", "PURPLE", "RED"};
    for (int i = 0; i < 7; i++) {
        tft.setTextColor(SHAPE_COLORS[i], C_BLACK);
        tft.drawString(colorNames[i], 120, startY + (i * spacing));
    }
}

void drawBlock(int gx, int gy, uint32_t color) {
    int px = gx * BLOCK_SIZE;
    int py = gy * BLOCK_SIZE;
    if (color == C_BLACK) {
        tft.fillRect(px, py, BLOCK_SIZE, BLOCK_SIZE, C_BLACK);
    } else {
        tft.fillRect(px, py, BLOCK_SIZE, BLOCK_SIZE, color);
        tft.drawRect(px, py, BLOCK_SIZE, BLOCK_SIZE, C_GREY); 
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
        if (blockY >= 0 && board[blockX][blockY] != C_BLACK) return false;
    }
    return true;
}

int getGhostY(int gx, int gy, int rot, int pieceType) {
    int ghostY = gy;
    while (isValidPosition(gx, ghostY + 1, rot, pieceType)) {
        ghostY++;
    }
    return ghostY;
}

void drawGhostOutline(int gx, int gy, int rot, int pieceType, uint32_t color) {
    for (int i = 0; i < 4; i++) {
        int px = (gx + SHAPES[pieceType][rot][i][0]) * BLOCK_SIZE;
        int py = (gy + SHAPES[pieceType][rot][i][1]) * BLOCK_SIZE;
        if (py >= 0) {
            tft.drawRect(px, py, BLOCK_SIZE, BLOCK_SIZE, color);
        }
    }
}

void drawBoard() {
    for (int x = 0; x < GRID_W; x++) {
        for (int y = 0; y < GRID_H; y++) {
            if (board[x][y] != C_BLACK) {
                drawBlock(x, y, board[x][y]);
            }
        }
    }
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

void checkScoreUpdate() {
    if (gameScore > highScore) {
        highScore = gameScore;
    }
}

void checkLines() {
    int linesToClear[4]; 
    int numLines = 0;

    for (int y = 0; y < GRID_H; y++) {
        bool isFull = true;
        for (int x = 0; x < GRID_W; x++) {
            if (board[x][y] == C_BLACK) {
                isFull = false; break;
            }
        }
        if (isFull) {
            linesToClear[numLines] = y;
            numLines++;
        }
    }

    if (numLines > 0) {
        for (int i = 0; i < numLines; i++) {
            for (int x = 0; x < GRID_W; x++) drawBlock(x, linesToClear[i], C_WHITE);
        }
        delay(120);

        for (int y = GRID_H - 1; y >= 0; y--) {
            bool isFull = true;
            for (int x = 0; x < GRID_W; x++) {
                if (board[x][y] == C_BLACK) {
                    isFull = false; break;
                }
            }

            if (isFull) {
                for (int yy = y; yy > 0; yy--) {
                    for (int xx = 0; xx < GRID_W; xx++) board[xx][yy] = board[xx][yy - 1];
                }
                for (int xx = 0; xx < GRID_W; xx++) board[xx][0] = C_BLACK;
                y++; 
            }
        }
        
        gameLines += numLines;
        gameLevel = gameLines / 10;
        dropSpeed = max(100, 1000 - ((int)gameLevel * 85));

        int multiplier = gameLevel + 1;
        if (numLines == 1) gameScore += 40 * multiplier;
        else if (numLines == 2) gameScore += 100 * multiplier;
        else if (numLines == 3) gameScore += 300 * multiplier;
        else if (numLines == 4) gameScore += 1200 * multiplier;

        checkScoreUpdate();
        drawUI(); 
    }
}

void setGameOver() {
    currentState = GAME_OVER;
    preferences.putUInt("highscore", highScore);
    noTone(SPEAKER_PIN); 
    tft.setTextDatum(textdatum_t::middle_center);
    tft.setTextColor(C_RED, C_BLACK);
    tft.drawString("GAME OVER", 80, 160); 
}

void spawnPiece() {
    gridX = 4; 
    gridY = 0;
    rotState = 0;
    currentPiece = nextPiece; 
    nextPiece = esp_random() % 7; 
    
    if (!isValidPosition(gridX, gridY, rotState, currentPiece)) {
        setGameOver();
    } else {
        drawUI(); 
    }
}

void resetGame() {
    for(int x = 0; x < GRID_W; x++) {
        for(int y = 0; y < GRID_H; y++) board[x][y] = C_BLACK;
    }
    gameScore = 0;
    gameLevel = 0;
    gameLines = 0;
    dropSpeed = 1000;
    
    // Reseteo del Audio MIDI
    trackStartTime = millis();
    currentMidiNote = 0; 
    
    nextPiece = esp_random() % 7; 
    
    tft.fillScreen(C_BLACK);
    drawUI(); 
    spawnPiece();
    forceFullRedraw = true; 
}

// --- BLUEPAD32 CALLBACKS ---
void onConnectedController(ControllerPtr ctl) {
    if (myController == nullptr) myController = ctl;
}

void onDisconnectedController(ControllerPtr ctl) {
    if (myController == ctl) {
        myController = nullptr;
        currentState = CONNECTING; 
        noTone(SPEAKER_PIN);
        drawConnectingScreen(); 
    }
}

void setup() {
    Serial.begin(115200);
    
    pinMode(SPEAKER_PIN, OUTPUT);
    
    preferences.begin("tetris", false); 
    highScore = preferences.getUInt("highscore", 0); 

    tft.init();
    tft.setRotation(2); 
    drawConnectingScreen();
    BP32.setup(&onConnectedController, &onDisconnectedController);
}

void loop() {
    BP32.update();
    unsigned long currentMillis = millis();
    
    // Ejecuta el motor de audio en cada vuelta del loop
    playBackgroundMusic();

    if (myController && myController->isConnected()) {
        
        bool currBtnA = myController->a();
        bool currBtnB = myController->b();
        bool currBtnY = myController->y();
        bool currBtnL1 = myController->l1();
        bool currBtnR1 = myController->r1();
        
        bool currUp = (myController->dpad() & DPAD_UP) || (myController->axisY() < -100);
        bool currDown = (myController->dpad() & DPAD_DOWN) || (myController->axisY() > 100);
        bool currLeft = (myController->dpad() & DPAD_LEFT) || (myController->axisX() < -100);
        bool currRight = (myController->dpad() & DPAD_RIGHT) || (myController->axisX() > 100);

        bool pressA = currBtnA && !prevBtnA;
        bool pressB = currBtnB && !prevBtnB;
        bool pressY = currBtnY && !prevBtnY;
        bool pressL1 = currBtnL1 && !prevBtnL1;
        bool pressR1 = currBtnR1 && !prevBtnR1;
        
        bool pressUp = currUp && !prevUp;
        bool pressDown = currDown && !prevDown;
        bool pressLeft = currLeft && !prevLeft;
        bool pressRight = currRight && !prevRight;

        if (currentState == CONNECTING) {
            currentState = PRESS_START;
            tft.fillScreen(C_BLACK);
            tft.setTextSize(2);
            tft.setTextDatum(textdatum_t::middle_center);
            tft.setTextColor(C_GREEN, C_BLACK);
            tft.drawString("Connected!", 120, 140);
            tft.setTextColor(C_WHITE, C_BLACK);
            tft.drawString("Press (A)", 120, 180);
        } 
        else if (currentState == PRESS_START || currentState == GAME_OVER) {
            if (pressA) { 
                currentState = PLAYING;
                resetGame();
            }
        } 
        else if (currentState == PLAYING) {
            
            if (currentMillis - lastDropTime > dropSpeed) {
                if (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) {
                    gridY++; 
                } else {
                    lockPiece();   
                    checkLines(); 
                    spawnPiece();  
                    forceFullRedraw = true; 
                }
                lastDropTime = currentMillis;
            }

            bool inputProcessed = false;

            if (pressLeft || (currLeft && (currentMillis - lastInputTime > INPUT_COOLDOWN))) {
                if (isValidPosition(gridX - 1, gridY, rotState, currentPiece)) { gridX--; inputProcessed = true; }
            }
            else if (pressRight || (currRight && (currentMillis - lastInputTime > INPUT_COOLDOWN))) {
                if (isValidPosition(gridX + 1, gridY, rotState, currentPiece)) { gridX++; inputProcessed = true; }
            }
            else if (pressUp || pressY) {
                int hardDropCells = 0; 
                while (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) {
                    gridY++; 
                    hardDropCells++;
                }
                
                if (hardDropCells > 0) {
                    gameScore += (hardDropCells * 2); 
                    checkScoreUpdate();
                    drawUI(); 
                }

                lockPiece();
                checkLines(); 
                spawnPiece();
                inputProcessed = true;
                lastDropTime = currentMillis; 
                forceFullRedraw = true; 
            }
            else if (pressDown || (currDown && (currentMillis - lastInputTime > INPUT_COOLDOWN))) {
                if (isValidPosition(gridX, gridY + 1, rotState, currentPiece)) { 
                    gridY++; 
                    gameScore += 1; 
                    checkScoreUpdate();
                    drawUI();       
                    inputProcessed = true; 
                    lastDropTime = currentMillis; 
                }
            }
            else if (pressB || pressR1) {
                int nextRot = (rotState + 1) % 4; 
                if (isValidPosition(gridX, gridY, nextRot, currentPiece)) { rotState = nextRot; inputProcessed = true; }
            }
            else if (pressA || pressL1) {
                int nextRot = (rotState + 3) % 4; 
                if (isValidPosition(gridX, gridY, nextRot, currentPiece)) { rotState = nextRot; inputProcessed = true; }
            }

            if (inputProcessed) lastInputTime = currentMillis;

            if (forceFullRedraw || gridX != oldX || gridY != oldY || rotState != oldRot || currentPiece != oldPiece) {
                
                if (forceFullRedraw) {
                    tft.fillRect(0, 0, 160, 320, C_BLACK);
                    drawBoard();
                } else {
                    int oldGhostY = getGhostY(oldX, oldY, oldRot, oldPiece);
                    if (oldGhostY > oldY) {
                        drawGhostOutline(oldX, oldGhostY, oldRot, oldPiece, C_BLACK);
                    }
                    drawPiece(oldX, oldY, oldRot, oldPiece, C_BLACK);
                }

                int newGhostY = getGhostY(gridX, gridY, rotState, currentPiece);
                if (newGhostY > gridY) {
                    drawGhostOutline(gridX, newGhostY, rotState, currentPiece, C_WHITE);
                }
                
                drawPiece(gridX, gridY, rotState, currentPiece, SHAPE_COLORS[currentPiece]); 
                
                oldX = gridX;
                oldY = gridY;
                oldRot = rotState;
                oldPiece = currentPiece;
                forceFullRedraw = false; 
            }
        }

        prevBtnA = currBtnA;
        prevBtnB = currBtnB;
        prevBtnY = currBtnY;
        prevBtnL1 = currBtnL1;
        prevBtnR1 = currBtnR1;
        prevUp = currUp;
        prevDown = currDown;
        prevLeft = currLeft;
        prevRight = currRight;
    }
    delay(10); 
}