#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <avr/pgmspace.h> // Required for PROGMEM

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

// LED Grid Configuration
const int NUM_COLS = 4;
const int NUM_ROWS = 4; // How many rows visible on the LED grid
// const int HIT_ROW = NUM_ROWS - 1; // The row where notes are hit (bottom row, index 3) - NO LONGER USED

// Game & Timing
const unsigned long FALL_DURATION = 1000; // Time (ms) for a note to fall from top to hit line (NEW)
const unsigned long HIT_WINDOW_MS = 100;  // +/- milliseconds around FALL_DURATION to register a hit (NEW)
const unsigned long HIT_SOUND_DURATION_MS = 100; // Duration for hit sounds (ms) - adjust as needed
const unsigned long MISS_SOUND_DURATION_MS = 150; // Duration for miss sounds (ms) - can be different
float tempoMultiplier = 1.0; // Tempo adjustment (0.5x to 2.0x) - Will be overridden for debug
// const unsigned long NOTE_FALL_INTERVAL_BASE = 300; // NO LONGER USED
// unsigned long currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE; // NO LONGER USED

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;   // Milliseconds for button debounce
const unsigned long HOLD_THRESHOLD = 1000; // Milliseconds to register a hold
const unsigned long TAP_THRESHOLD = 400;   // Max milliseconds for a tap

// --- Data Structures ---
// Represents an active note falling on the grid
struct ActiveNote {
    int col;
    // int row; // NO LONGER USED - Replaced by spawnTime calculation
    unsigned long spawnTime; // Song time when the note was spawned (ms) (MODIFIED)
    int freq;
    uint16_t durationMs; // Original duration of the note from song data (for potential future use)
};

// Static Array for Active Notes on Screen
const int MAX_ACTIVE_NOTES = 16; // Adjust based on song density and NUM_ROWS
ActiveNote activeNotes[MAX_ACTIVE_NOTES]; // Static array
int activeNotesCount = 0;

// Structure to hold note data in PROGMEM
struct SongNote {
  unsigned long startTimeMs; // Absolute time from song start (ms) to spawn the note
  uint16_t frequency;       // Hz
  unsigned long durationMs; // How long the note lasts (ms) - currently unused by gameplay
  uint8_t column;           // 0-3
};

// Data for Basket Case (Place your PROGMEM data here)
const SongNote basketCaseSong[] PROGMEM = {
  { 0, 466, 471, 2 },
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

// --- Global Variables ---
LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);

// Game State
enum GameState { PLAYING, PAUSED, GAME_OVER };
GameState currentState = PLAYING;
GameState previousState = GAME_OVER; // Initial dummy state
unsigned long stateEntryTime = 0;

// Timing
unsigned long songStartTime = 0;
unsigned long pauseStartTime = 0;
unsigned long totalPausedTime = 0;
// unsigned long lastNoteFallTime = 0; // NO LONGER USED

// Score
int score = 0;
int combo = 0;

// PROGMEM Song Reading State
int currentProgmemNoteIndex = 0;
unsigned long nextNoteAbsSpawnTime = 0;
uint16_t nextNoteFreq = 0;
unsigned long nextNoteDurationMs = 0;
uint8_t nextNoteColumn = 0;

// --- Function Prototypes ---
// Input Handling
void handleNavButton();
void handlePotentiometer();
// State Management
void changeState(GameState newState);
// Active Note Management
void initActiveNotes();
bool addActiveNoteFromData(int freq, int col, uint16_t durMs, unsigned long currentSongTime); // Added currentSongTime
void removeActiveNoteAtIndex(int index);
// Game Logic
void runGame();
void spawnNotes(unsigned long currentSongTime);
// void updateNotesFall(); // REMOVED
void checkHits(unsigned long currentSongTime); // Added currentSongTime
void checkMisses(unsigned long currentSongTime); // NEW Function
// LED & Display
void updateLEDGrid(unsigned long currentSongTime); // Added currentSongTime
void clearLEDGrid();
void updateDisplay();
void updateDisplayPlaying();
void updateDisplayPaused();
void updateDisplayGameOver();
// PROGMEM Loading
bool readNextNoteFromProgmem();
// Buzzer Control
void playHitSound(int frequency);
void playMissSound(int frequency);


// === SETUP ===
void setup() {
    Serial.begin(115200);
    Serial.println(F("--- Rhythm Game Starting (Time-Based Fall) ---"));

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
    lcd.print(F("Loading Song..."));

    initActiveNotes();
    score = 0;
    combo = 0;
    totalPausedTime = 0;
    currentProgmemNoteIndex = 0;
    nextNoteAbsSpawnTime = 0;

    // *** DEBUG: Force fixed tempo *** (Optional, keep if desired)
    tempoMultiplier = 1.0; // Set tempo for initial testing
    // currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier); // NO LONGER USED
    // currentNoteFallInterval = constrain(currentNoteFallInterval, 100, 1000); // NO LONGER USED
    // Serial.print(F("DEBUG: Using Tempo Multiplier = ")); Serial.println(tempoMultiplier); // Can keep if tempo is used

    if (!readNextNoteFromProgmem()) {
        Serial.println(F("ERROR: No notes found!"));
        lcd.clear();
        lcd.print(F("Error: No Notes"));
        while(true);
    }

    changeState(PLAYING); // Initial state
    songStartTime = millis();
    // lastNoteFallTime = songStartTime + currentNoteFallInterval; // NO LONGER USED
    stateEntryTime = songStartTime;

    lcd.clear();
    Serial.println(F("Setup Complete. Starting Game..."));
}

// === MAIN LOOP ===
void loop() {
    handleNavButton();
    handlePotentiometer(); // Still disabled internally

    switch (currentState) {
        case PLAYING: runGame(); break;
        case PAUSED: break;
        case GAME_OVER: break;
    }

    unsigned long now = millis();
    unsigned long currentSongTime = (currentState == PLAYING) ? (now - songStartTime - totalPausedTime) : 0; // Calculate once

    updateDisplay();

    if (currentState == PLAYING || currentState == PAUSED) {
       updateLEDGrid(currentSongTime); // Pass currentSongTime
    } else if (currentState == GAME_OVER) {
       clearLEDGrid(); // Optionally clear grid or show final pattern
    }
}

// === INPUT HANDLING ===
void handlePotentiometer() {
    // *** DEBUG: Potentiometer still disabled ***
    return;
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

    if (reading != lastRawNavButtonState) {
        navButtonDebounceTime = now;
    }
    lastRawNavButtonState = reading;

    if ((now - navButtonDebounceTime) > DEBOUNCE_DELAY) {
        if (reading != navButtonState) {
            navButtonState = reading;

            if (navButtonState == LOW) {
                navButtonPressStartTime = now;
                navButtonHeld = false;
            } else {
                unsigned long pressDuration = now - navButtonPressStartTime;
                if (!navButtonHeld && pressDuration < TAP_THRESHOLD) {
                    if (currentState == PLAYING) changeState(PAUSED);
                    else if (currentState == PAUSED) changeState(PLAYING);
                    else if (currentState == GAME_OVER) setup(); // Restart
                }
                navButtonHeld = false;
            }
        }
    }

    if (navButtonState == LOW && !navButtonHeld) {
        if (now - navButtonPressStartTime >= HOLD_THRESHOLD) {
            navButtonHeld = true;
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
    Serial.print(F("State Change: ")); // DEBUG
    // Add printing of state enum values if needed for clarity
    Serial.print(previousState);
    Serial.print(F(" -> "));
    Serial.println(newState); // DEBUG

    if (oldState == PLAYING) {
         noTone(BUZZER_PIN);
    }

    previousState = oldState;
    currentState = newState;
    stateEntryTime = millis();

    if (newState == PLAYING) {
        if (previousState == PAUSED) {
            unsigned long pausedDuration = millis() - pauseStartTime;
            totalPausedTime += pausedDuration;
            // lastNoteFallTime += pausedDuration; // NO LONGER USED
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

// MODIFIED: Added currentSongTime to record spawn time
bool addActiveNoteFromData(int freq, int col, uint16_t durMs, unsigned long currentSongTime) {
    if (activeNotesCount >= MAX_ACTIVE_NOTES) {
        Serial.println(F("WARN: MAX NOTES REACHED, DROPPING!")); // DEBUG
        return false;
    }
    activeNotes[activeNotesCount].col = col;
    // activeNotes[activeNotesCount].row = 0; // NO LONGER USED
    activeNotes[activeNotesCount].spawnTime = currentSongTime; // Record spawn time (MODIFIED)
    activeNotes[activeNotesCount].freq = freq;
    activeNotes[activeNotesCount].durationMs = durMs;
    activeNotesCount++;
    // Serial.print(F("Note Added: C=")); Serial.print(col); Serial.print(F(" Count=")); Serial.println(activeNotesCount); // DEBUG (Optional)
    return true;
}

void removeActiveNoteAtIndex(int index) {
    if (index < 0 || index >= activeNotesCount) {
        Serial.print(F("ERROR: Invalid remove index: ")); Serial.println(index); // DEBUG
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

    // Note positions are now calculated on-the-fly in updateLEDGrid
    // if (now - lastNoteFallTime >= currentNoteFallInterval) { // REMOVED Block
    //      updateNotesFall();
    //      lastNoteFallTime += currentNoteFallInterval;
    //      if (lastNoteFallTime < now - currentNoteFallInterval) {
    //          lastNoteFallTime = now;
    //      }
    // }

    checkHits(currentSongTime); // Check hits based on time
    checkMisses(currentSongTime); // NEW: Check for missed notes based on time

    if (currentProgmemNoteIndex >= basketCaseSongLength && activeNotesCount == 0) {
        changeState(GAME_OVER);
        return;
    }
}

// MODIFIED: Pass currentSongTime to addActiveNoteFromData
void spawnNotes(unsigned long currentSongTime) {
    while (currentProgmemNoteIndex < basketCaseSongLength && currentSongTime >= nextNoteAbsSpawnTime) {
        if (nextNoteFreq > 0) {
             // Pass currentSongTime when adding the note
             addActiveNoteFromData(nextNoteFreq, nextNoteColumn, nextNoteDurationMs, currentSongTime);
        }
        if (!readNextNoteFromProgmem()) {
            break;
        }
    }
}

// void updateNotesFall() { // REMOVED Function
// }

// MODIFIED: Check hits based on elapsed time vs FALL_DURATION
void checkHits(unsigned long currentSongTime) {
    for (int col = 0; col < NUM_COLS; col++) {
        if (digitalRead(buttonPins[col]) == LOW) { // Consider debouncing here if needed
            for (int i = activeNotesCount - 1; i >= 0; i--) {
                if (activeNotes[i].col == col) {
                    unsigned long elapsed = currentSongTime - activeNotes[i].spawnTime;
                    // Check if the note is within the hit window around the target fall duration
                    // Using long conversion to handle potential wrap-around is good practice, though less likely here
                    if (abs((long)elapsed - (long)FALL_DURATION) <= HIT_WINDOW_MS) {
                        // Serial.print(F("HIT: C=")); Serial.print(col); Serial.print(F(" Index=")); Serial.println(i); // DEBUG
                        playHitSound(activeNotes[i].freq);
                        combo++;
                        score += 10 * combo; // Or your scoring logic
                        removeActiveNoteAtIndex(i);
                        break; // Only hit one note per column per check cycle
                    }
                    // Optional: Add penalty logic if a button is pressed WAY outside the window?
                }
            }
             // Optional: Add penalty for pressing a button when NO note is near the hit zone in that column?
             // Might require checking all notes in the column first.
        }
    }
}

// NEW FUNCTION: Check for notes that have passed the hit window without being hit
void checkMisses(unsigned long currentSongTime) {
    for (int i = activeNotesCount - 1; i >= 0; i--) {
        unsigned long elapsed = currentSongTime - activeNotes[i].spawnTime;
        // If the time elapsed since spawn exceeds the allowed fall duration + hit window, it's a miss
        if (elapsed > (FALL_DURATION + HIT_WINDOW_MS)) {
             // Serial.print(F("MISS: Index=")); Serial.print(i); Serial.print(F(" Elapsed=")); Serial.println(elapsed); // DEBUG
            if (activeNotes[i].freq > 0) { // Don't play miss sound for rests if they exist
                 playMissSound(activeNotes[i].freq);
            }
            removeActiveNoteAtIndex(i); // Remove the missed note
            combo = 0; // Reset combo on miss
            score -= 5; // Optional penalty
            if (score < 0) score = 0;
        }
    }
}


// === Buzzer Control ===
void playHitSound(int frequency) {
    tone(BUZZER_PIN, frequency, HIT_SOUND_DURATION_MS);
}

void playMissSound(int frequency) {
    // Maybe use a different, lower tone for misses? e.g., tone(BUZZER_PIN, 100, MISS_SOUND_DURATION_MS);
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
// MODIFIED: Calculate displayRow based on elapsed time
void updateLEDGrid(unsigned long currentSongTime) {
    uint16_t ledState = 0;

    // DEBUG: Print active notes being processed
    // Serial.print(millis()); Serial.print(F(" | updateLEDGrid | Processing ")); Serial.print(activeNotesCount); Serial.println(F(" notes:")); // Optional Debug

    for (int i = 0; i < activeNotesCount; i++) {
        // Calculate the fraction of the fall completed.
        float fraction = (float)(currentSongTime - activeNotes[i].spawnTime) / FALL_DURATION;

        // Clamp fraction between 0 and 1
        // Allow fraction > 1 so notes appear *on* the hit row briefly before being removed by checkMisses
        if (fraction < 0.0f) fraction = 0.0f;
        // if (fraction > 1.0f) fraction = 1.0f; // Clamping to 1 might make notes disappear slightly early

        // Interpolate the row. Assumes row 0 is top, row (NUM_ROWS - 1) is bottom/hit row.
        // Integer conversion will truncate, effectively placing the note on the row.
        int displayRow = (int)(fraction * (NUM_ROWS - 1));

        // Ensure displayRow is within valid grid bounds after calculation
         if (displayRow < 0) displayRow = 0;
         if (displayRow >= NUM_ROWS) displayRow = NUM_ROWS - 1; // Keep it on the last row if fraction >= 1

        // Calculate the bit index on the 16-bit grid (assuming row-major order).
        int bitIndex = displayRow * NUM_COLS + activeNotes[i].col;

        // DEBUG: Print calculated position
        // Serial.print(F("  Note[")); Serial.print(i); Serial.print(F("]:"));
        // Serial.print(F(" SpawnT=")); Serial.print(activeNotes[i].spawnTime);
        // Serial.print(F(" Elapsed=")); Serial.print(currentSongTime - activeNotes[i].spawnTime);
        // Serial.print(F(" Frac=")); Serial.print(fraction, 3); // Print float with 3 decimals
        // Serial.print(F(" -> CalcRow=")); Serial.print(displayRow);
        // Serial.print(F(", C=")); Serial.print(activeNotes[i].col);
        // Serial.print(F(" -> bitIndex=")); Serial.println(bitIndex);

        if (bitIndex >= 0 && bitIndex < 16) { // Ensure valid index for 16 LEDs
            bitSet(ledState, bitIndex);
        } else {
             // This error shouldn't happen with the clamping above, but good to keep.
             Serial.print(F("  ERROR: Invalid bitIndex ")); Serial.println(bitIndex); // DEBUG
        }
    }

    // DEBUG: Print the final calculated state before sending
    // Serial.print(F("  Final ledState (binary): ")); Serial.println(ledState, BIN);
    // Serial.print(F("  Final ledState (hex): 0x")); Serial.println(ledState, HEX);
    // Serial.println(F("---")); // Separator for readability // END OF DEBUG BLOCK

    // Send data to shift registers (Original Order: High byte first)
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF); // High byte
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);        // Low byte
    digitalWrite(LATCH_PIN, HIGH);
}

void clearLEDGrid() {
     digitalWrite(LATCH_PIN, LOW);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     digitalWrite(LATCH_PIN, HIGH);
}


// === Display Updates ===
// (No changes needed in display functions for this logic change)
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
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- PAUSED --    "));
    lcd.setCursor(0, 1);
    // Display fixed tempo if used, or remove if potentiometer is enabled
    snprintf(buffer, sizeof(buffer), "Tempo: %.2fx FIX ", tempoMultiplier);
    lcd.print(buffer);
}

void updateDisplayGameOver() {
    static int lastScore = -1;
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- GAME OVER -- "));
    // Update score display only once upon entering game over or if score changes (unlikely)
    if (score != lastScore || previousState == PLAYING) {
        lcd.setCursor(0, 1);
        snprintf(buffer, sizeof(buffer), "Final: %-8d", score);
    }
}