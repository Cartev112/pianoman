#include <math.h>
#include <stdlib.h> // For malloc, realloc, free (though not used currently for notes)
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <avr/pgmspace.h> // For PROGMEM

// --- Configuration Constants ---
// Hardware Pins (Ensure these match your wiring!)
const int LATCH_PIN = 8;  // Shift Register Latch (STCP/RCK)
const int CLOCK_PIN = A0; // Shift Register Clock (SHCP/SRCK) (Digital 14)
const int DATA_PIN  = A2; // Shift Register Data (DS/SER) (Digital 16)
const int buttonPins[] = {2, 3, 4, 5}; // Column buttons (Connect to GND when pressed)
const int navButtonPin = 6;           // Navigation button (Connect to GND when pressed)
const int BUZZER_PIN = 7;           // Buzzer
const int POT_PIN = A1;             // Potentiometer analog input

// LCD Configuration
const int LCD_ADDR = 0x27; // Typical I2C Address (Verify with I2C Scanner if unsure)
const int LCD_COLS = 16;
const int LCD_ROWS = 2;

// LED Grid
const int NUM_COLS = 4;
const int NUM_ROWS = 4; // How many rows visible on the LED grid
const int HIT_ROW = NUM_ROWS - 1; // The row where notes are hit (bottom row, index 3)

// Game & Timing
const unsigned long NOTE_FALL_INTERVAL_BASE = 300; // Base milliseconds for note to fall one row
const unsigned long HIT_SOUND_DURATION_MS = 100; // Duration for hit sounds (ms) - adjust as needed
const unsigned long MISS_SOUND_DURATION_MS = 150; // Duration for miss sounds (ms) - can be different
float tempoMultiplier = 1.0; // Tempo adjustment (0.5x to 2.0x)
unsigned long currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE;

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;   // Milliseconds for button debounce
const unsigned long HOLD_THRESHOLD = 1000; // Milliseconds to register a hold
const unsigned long TAP_THRESHOLD = 400;   // Max milliseconds for a tap

// --- Data Structures ---
// Represents an active note falling on the grid
struct ActiveNote {
    int col;
    int row; // Current visual row (0 = top, NUM_ROWS-1 = bottom)
    int freq;
    uint16_t durationMs; // Original duration of the note from song data (for potential future use)
};

// Static Array for Active Notes on Screen
const int MAX_ACTIVE_NOTES = 16; // Adjust based on song density and NUM_ROWS
ActiveNote activeNotes[MAX_ACTIVE_NOTES]; // Static array
int activeNotesCount = 0;

// --- PROGMEM Song Data ---
// Structure to hold note data in PROGMEM
struct SongNote {
  unsigned long startTimeMs; // Absolute time from song start (ms) to spawn the note
  uint16_t frequency;       // Hz
  unsigned long durationMs; // How long the note lasts (ms) - currently unused by gameplay
  uint8_t column;           // 0-3
};

// Data for Basket Case (Place your PROGMEM data here)
const SongNote basketCaseSong[] PROGMEM =     {{ 0, 466, 471, 2 },
{ 529, 415, 176, 0 },
{ 706, 391, 176, 3 },
{ 882, 415, 353, 0 },
{ 1235, 466, 1235, 2 },
{ 2471, 587, 353, 2 },
{ 2824, 622, 353, 3 },
{ 3176, 587, 235, 2 },
{ 3529, 523, 176, 0 },
{ 3706, 466, 176, 2 },
{ 4059, 466, 1235, 2 },
{ 5294, 587, 235, 2 },
{ 5647, 622, 353, 3 },
{ 6000, 587, 235, 2 },
{ 6353, 523, 176, 0 },
{ 6529, 466, 176, 2 },
{ 6882, 466, 176, 2 },
{ 7235, 466, 176, 2 },
{ 7588, 466, 176, 2 },
{ 7941, 587, 176, 2 },
{ 8118, 622, 176, 3 },
{ 8294, 587, 176, 2 },
{ 8471, 587, 471, 2 },
{ 11294, 466, 471, 2 },
{ 11824, 415, 176, 0 },
{ 12000, 391, 176, 3 },
{ 12176, 415, 353, 0 },
{ 12529, 466, 1235, 2 },
{ 13765, 587, 353, 2 },
{ 14118, 622, 353, 3 },
{ 14471, 587, 235, 2 },
{ 14824, 523, 176, 0 },
{ 15000, 466, 176, 2 },
{ 15353, 466, 1235, 2 },
{ 16588, 587, 235, 2 },
{ 16941, 622, 353, 3 },
{ 17294, 587, 235, 2 },
{ 17647, 523, 176, 0 },
{ 17824, 466, 176, 2 },
{ 18176, 466, 176, 2 },
{ 18529, 466, 176, 2 },
{ 18882, 466, 176, 2 },
{ 19235, 698, 176, 1 },
{ 19412, 783, 176, 3 },
{ 19588, 698, 176, 1 },
{ 19765, 698, 471, 1 },
{ 23118, 415, 176, 0 },
{ 23294, 523, 176, 0 },
{ 23471, 622, 353, 3 },
{ 23824, 622, 176, 3 },
{ 24176, 587, 353, 2 },
{ 24529, 523, 353, 0 },
{ 24882, 523, 353, 0 },
{ 25235, 466, 176, 2 },
{ 25412, 466, 353, 2 },
{ 28765, 415, 176, 0 },
{ 28941, 523, 176, 0 },
{ 29118, 622, 353, 3 },
{ 29471, 622, 176, 3 },
{ 29824, 587, 353, 2 },
{ 30176, 523, 353, 0 },
{ 30529, 523, 353, 0 },
{ 30882, 466, 176, 2 },
{ 31059, 466, 353, 2 },
{ 33706, 391, 176, 3 },
{ 33882, 415, 353, 0 },
{ 34235, 415, 353, 0 },
{ 34588, 523, 176, 0 },
{ 34765, 622, 235, 3 },
{ 35118, 587, 176, 2 },
{ 36176, 523, 353, 0 },
{ 36529, 466, 118, 2 },
{ 36706, 466, 353, 2 },
{ 37059, 466, 353, 2 },
{ 37412, 554, 176, 1 },
{ 37588, 698, 235, 1 },
{ 37941, 698, 118, 1 },
{ 38294, 622, 471, 3 },
{ 39000, 587, 353, 2 },
{ 39529, 622, 353, 3 },
{ 39882, 523, 353, 0 },
{ 40235, 523, 353, 0 },
{ 40588, 415, 176, 0 },
{ 40765, 466, 176, 2 },
{ 41294, 466, 176, 2 },
{ 41471, 466, 176, 2 },
{ 41647, 523, 176, 0 },
{ 41824, 622, 471, 3 },
{ 42353, 622, 945, 3 },
}; // End of basketCaseSong

// Calculate the number of notes in the song array
const int basketCaseSongLength = sizeof(basketCaseSong) / sizeof(SongNote);
int currentProgmemNoteIndex = 0; // Index of the next note to read from PROGMEM

// --- Game State ---
enum GameState {
    PLAYING,
    PAUSED,
    GAME_OVER
};
GameState currentState = PLAYING; // Start directly in PLAYING state after setup
GameState previousState = PLAYING; // Track previous state for conditional initialization
unsigned long stateEntryTime = 0; // Time when the current state was entered

// --- Game Variables ---
int score = 0;
int combo = 0;
unsigned long songStartTime = 0;   // millis() when the song playback started
unsigned long pauseStartTime = 0;    // millis() when pause began
unsigned long totalPausedTime = 0; // Total time spent paused during the song
unsigned long lastNoteFallTime = 0; // millis() when notes last moved down

// --- On-Demand Note Reading Variables (from PROGMEM) ---
unsigned long nextNoteAbsSpawnTime = 0; // Absolute time from song start (ms) to spawn/play
int           nextNoteFreq = 0;
int           nextNoteColumn = 0;
unsigned long nextNoteDurationMs = 0; // The duration value read from PROGMEM for this note

// --- Hardware Objects ---
LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);

// === Function Prototypes ===
// Loop and Setup
void loop();
void setup();
// State Management
void changeState(GameState newState);
// Active Note Management
void initActiveNotes();
bool addActiveNoteFromData(int freq, int col, uint16_t durMs);
void removeActiveNoteAtIndex(int index);
// Game Logic
void runGame();
void spawnNotes(unsigned long currentSongTime);
void updateNotesFall();
void checkHits();
// LED Grid
void updateLEDGrid();
void clearLEDGrid();
// Input Handling
void handleNavButton();
void handlePotentiometer();
// Display Updates
void updateDisplay();
void updateDisplayPlaying();
void updateDisplayPaused();
void updateDisplayGameOver();
// PROGMEM Loading
bool readNextNoteFromProgmem();
// Buzzer Control
void playHitSound(int frequency); // Centralized hit sound function
void playMissSound(int frequency); // Centralized miss sound function


// === SETUP ===
void setup() {
    // Serial.begin(115200); // Re-disable Serial for performance
    // Serial.println(F("--- Rhythm Game Starting ---"));

    pinMode(LATCH_PIN, OUTPUT);
    pinMode(CLOCK_PIN, OUTPUT);
    pinMode(DATA_PIN, OUTPUT);
    digitalWrite(LATCH_PIN, LOW);

    for (int i = 0; i < NUM_COLS; i++) {
        pinMode(buttonPins[i], INPUT_PULLUP);
    }
    pinMode(navButtonPin, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(POT_PIN, INPUT);

    Wire.begin();
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print(F("Loading Song..."));

    initActiveNotes();
    score = 0;
    combo = 0;
    totalPausedTime = 0;
    currentProgmemNoteIndex = 0;
    nextNoteAbsSpawnTime = 0;

    // Calculate initial fall interval based on default tempo
    tempoMultiplier = 1.0; // Start at default tempo
    currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier);
    currentNoteFallInterval = constrain(currentNoteFallInterval, 100, 1000);

    if (!readNextNoteFromProgmem()) {
        // Serial.println(F("ERROR: No notes found!"));
        lcd.clear();
        lcd.print(F("Error: No Notes"));
        while(true);
    }

    changeState(PLAYING);
    songStartTime = millis();
    // Initialize lastNoteFallTime using the calculated initial interval
    lastNoteFallTime = songStartTime + currentNoteFallInterval;
    stateEntryTime = songStartTime;

    lcd.clear();
    // Serial.println(F("Setup Complete. Starting Game..."));
}

// === MAIN LOOP ===
void loop() {
    // Handle inputs first
    handleNavButton();
    handlePotentiometer(); // Re-enabled

    // Run game logic based on state
    switch (currentState) {
        case PLAYING:
            runGame();
            break;
        case PAUSED:
            // Logic paused
            break;
        case GAME_OVER:
            // Logic stopped
            break;
    }

    // Update outputs
    updateDisplay(); // Update LCD

    // Update LED grid (will use calculated state now)
    if (currentState == PLAYING || currentState == PAUSED) {
       updateLEDGrid();
    } else if (currentState == GAME_OVER) {
       updateLEDGrid(); // Keep last state visible until restart
       // clearLEDGrid(); // Or uncomment to clear grid on game over
    }
}

// === INPUT HANDLING ===
void handlePotentiometer() {
    // Restore potentiometer reading
    static unsigned long lastPotReadTime = 0;
    const unsigned long POT_READ_INTERVAL = 100; // Read every 100ms

    unsigned long now = millis();
    if (now - lastPotReadTime >= POT_READ_INTERVAL) {
        lastPotReadTime = now;

        int potValue = analogRead(POT_PIN);
        // Map 0-1023 to 0.5 - 2.0 multiplier
        float newMultiplier = 0.5 + (1.5 * ((float)potValue / 1023.0));

        // Apply a small hysteresis to prevent jitter
        if (abs(newMultiplier - tempoMultiplier) > 0.05) {
            tempoMultiplier = newMultiplier;
            // Recalculate fall interval based on new tempo
            currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier);

            // Clamp interval to reasonable limits
            currentNoteFallInterval = constrain(currentNoteFallInterval, 100, 1000); // Min 100ms, Max 1000ms
        }
    }
}

// State variables for nav button
byte navButtonState = HIGH;
byte lastRawNavButtonState = HIGH;
unsigned long navButtonDebounceTime = 0;
unsigned long navButtonPressStartTime = 0;
bool navButtonHeld = false;

void handleNavButton() {
    byte reading = digitalRead(navButtonPin);
    unsigned long now = millis();

    // Debounce Logic
    if (reading != lastRawNavButtonState) {
        navButtonDebounceTime = now;
    }
    lastRawNavButtonState = reading;

    if ((now - navButtonDebounceTime) > DEBOUNCE_DELAY) {
        if (reading != navButtonState) {
            navButtonState = reading;

            if (navButtonState == LOW) { // Pressed Edge
                navButtonPressStartTime = now;
                navButtonHeld = false;
            } else { // Released Edge
                unsigned long pressDuration = now - navButtonPressStartTime;
                if (!navButtonHeld && pressDuration < TAP_THRESHOLD) { // Tap Action
                    if (currentState == PLAYING) changeState(PAUSED);
                    else if (currentState == PAUSED) changeState(PLAYING);
                    else if (currentState == GAME_OVER) setup(); // Restart
                }
                navButtonHeld = false; // Reset hold on release
            }
        }
    }

    // Check for Hold Action
    if (navButtonState == LOW && !navButtonHeld) {
        if (now - navButtonPressStartTime >= HOLD_THRESHOLD) {
            navButtonHeld = true; // Hold Action
             if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
                 setup(); // Restart game on hold
             }
        }
    }
}

// === State Management ===
void changeState(GameState newState) {
    if (newState == currentState) return;

    GameState oldState = currentState;
    // Serial.print(F("State Change: ")); Serial.print(previousState); // DEBUG
    // Serial.print(F(" -> ")); Serial.println(newState); // DEBUG

    if (oldState == PLAYING) {
         noTone(BUZZER_PIN); // Stop sounds when leaving PLAYING
    }

    previousState = oldState;
    currentState = newState;
    stateEntryTime = millis();

    if (newState == PLAYING) {
        if (previousState == PAUSED) { // Resuming from pause
            unsigned long pausedDuration = millis() - pauseStartTime;
            totalPausedTime += pausedDuration;
            lastNoteFallTime += pausedDuration;
        }
    } else if (newState == PAUSED) {
        pauseStartTime = millis();
        noTone(BUZZER_PIN);
    } else if (newState == GAME_OVER) {
        noTone(BUZZER_PIN);
    }

    updateDisplay();
}

// === Active Note Management ===
void initActiveNotes() {
    activeNotesCount = 0;
}

bool addActiveNoteFromData(int freq, int col, uint16_t durMs) {
    if (activeNotesCount >= MAX_ACTIVE_NOTES) {
        // Serial.println(F("WARN: MAX NOTES REACHED, DROPPING!")); // DEBUG
        return false; // Array full
    }
    activeNotes[activeNotesCount].col = col;
    activeNotes[activeNotesCount].row = 0; // Always spawn at top row
    activeNotes[activeNotesCount].freq = freq;
    activeNotes[activeNotesCount].durationMs = durMs;
    activeNotesCount++;
    return true;
}

void removeActiveNoteAtIndex(int index) {
    if (index < 0 || index >= activeNotesCount) {
        // Serial.print(F("ERROR: Invalid remove index: ")); Serial.println(index); // DEBUG
        return;
    }
    for (int i = index; i < activeNotesCount - 1; i++) {
        activeNotes[i] = activeNotes[i + 1];
    }
    activeNotesCount--;
}

// === Game Logic ===
void runGame() {
    unsigned long now = millis();
    unsigned long currentSongTime = now - songStartTime - totalPausedTime;

    spawnNotes(currentSongTime);

    if (now - lastNoteFallTime >= currentNoteFallInterval) {
         updateNotesFall();
         lastNoteFallTime += currentNoteFallInterval;
         if (lastNoteFallTime < now - currentNoteFallInterval) {
             lastNoteFallTime = now;
         }
    }

    checkHits();

    if (currentProgmemNoteIndex >= basketCaseSongLength && activeNotesCount == 0) {
        changeState(GAME_OVER);
        return;
    }
}

void spawnNotes(unsigned long currentSongTime) {
    while (currentProgmemNoteIndex < basketCaseSongLength && currentSongTime >= nextNoteAbsSpawnTime) {
        if (nextNoteFreq > 0) {
             addActiveNoteFromData(nextNoteFreq, nextNoteColumn, nextNoteDurationMs);
        }
        if (!readNextNoteFromProgmem()) {
            break;
        }
    }
}

void updateNotesFall() {
    for (int i = activeNotesCount - 1; i >= 0; i--) {
        activeNotes[i].row++;
        if (activeNotes[i].row >= NUM_ROWS) {
            if (activeNotes[i].freq > 0) {
                 playMissSound(activeNotes[i].freq);
            }
            removeActiveNoteAtIndex(i);
            combo = 0;
            score -= 5;
            if (score < 0) score = 0;
        }
    }
}

void checkHits() {
    for (int col = 0; col < NUM_COLS; col++) {
        if (digitalRead(buttonPins[col]) == LOW) {
            bool hitRegistered = false;
            for (int i = activeNotesCount - 1; i >= 0; i--) {
                if (activeNotes[i].col == col && activeNotes[i].row == HIT_ROW) {
                    playHitSound(activeNotes[i].freq);
                    combo++;
                    score += 10 * combo;
                    removeActiveNoteAtIndex(i);
                    hitRegistered = true;
                    break;
                }
            }
        }
    }
}


// === Buzzer Control ===
void playHitSound(int frequency) {
    tone(BUZZER_PIN, frequency, HIT_SOUND_DURATION_MS);
}

void playMissSound(int frequency) {
    tone(BUZZER_PIN, frequency, MISS_SOUND_DURATION_MS);
}


// === PROGMEM Song Reading ===
bool readNextNoteFromProgmem() {
    if (currentProgmemNoteIndex >= basketCaseSongLength) {
        return false;
    }
    nextNoteAbsSpawnTime = pgm_read_dword_near(&basketCaseSong[currentProgmemNoteIndex].startTimeMs);
    nextNoteFreq         = pgm_read_word_near(&basketCaseSong[currentProgmemNoteIndex].frequency);
    nextNoteDurationMs   = pgm_read_dword_near(&basketCaseSong[currentProgmemNoteIndex].durationMs);
    nextNoteColumn       = pgm_read_byte_near(&basketCaseSong[currentProgmemNoteIndex].column);
    currentProgmemNoteIndex++;
    return true;
}

// === LED Grid Update ===
void updateLEDGrid() {
    // Restore original logic: Calculate state based on activeNotes
    uint16_t ledState = 0;

    for (int i = 0; i < activeNotesCount; i++) {
        // Check if the note row is within the displayable range
        if (activeNotes[i].row >= 0 && activeNotes[i].row < NUM_ROWS) {
            int bitIndex = activeNotes[i].row * NUM_COLS + activeNotes[i].col;

            if (bitIndex >= 0 && bitIndex < 16) {
                bitSet(ledState, bitIndex);
            }
        }
    }

    // *** NOTE: Serial debugging removed for performance ***
    // Serial.print(millis()); Serial.print(F(" | updateLEDGrid | Active Notes: ")); Serial.print(activeNotesCount);
    // Serial.print(F(" | State: 0x")); Serial.println(ledState, HEX);

    // Send data to shift registers
    digitalWrite(LATCH_PIN, LOW);
    // Send HIGH byte first -> ends up in shift2 (controls bits 8-15 / LEDs 9-16)
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF);
    // Send LOW byte second -> ends up in shift1 (controls bits 0-7 / LEDs 1-8)
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);
    digitalWrite(LATCH_PIN, HIGH);
}

void clearLEDGrid() {
     digitalWrite(LATCH_PIN, LOW);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     digitalWrite(LATCH_PIN, HIGH);
}


// === Display Updates ===
void updateDisplay() {
    switch (currentState) {
        case PLAYING:   updateDisplayPlaying();   break;
        case PAUSED:    updateDisplayPaused();    break;
        case GAME_OVER: updateDisplayGameOver();  break;
    }
}

void updateDisplayPlaying() {
    static int lastScore = -1;
    static int lastCombo = -1;
    char buffer[LCD_COLS + 1];

    if (score != lastScore) {
        lcd.setCursor(0, 0);
        snprintf(buffer, sizeof(buffer), "Score: %-8d", score);
        lcd.print(buffer);
        lastScore = score;
    }
    if (combo != lastCombo) {
        lcd.setCursor(0, 1);
        snprintf(buffer, sizeof(buffer), "Combo: %-8d", combo);
        lcd.print(buffer);
        lastCombo = combo;
    }
}

void updateDisplayPaused() {
    // Restore dynamic tempo display
    static float lastTempo = -1.0;
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- PAUSED --    "));
    if (tempoMultiplier != lastTempo || previousState == PLAYING) { // Update if tempo changed or just entered pause
       lcd.setCursor(0, 1);
       snprintf(buffer, sizeof(buffer), "Tempo: %.2fx     ", tempoMultiplier);
       lcd.print(buffer);
       lastTempo = tempoMultiplier;
    }
}

void updateDisplayGameOver() {
    static int lastScore = -1;
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- GAME OVER -- "));
    if (score != lastScore || previousState == PLAYING) {
        lcd.setCursor(0, 1);
        snprintf(buffer, sizeof(buffer), "Final: %-8d", score);
        lcd.print(buffer);
        lastScore = score;
    }
}

