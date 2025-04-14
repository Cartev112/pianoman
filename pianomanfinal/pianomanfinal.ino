#include <math.h>
#include <stdlib.h> // For malloc, realloc, free (though not used currently for notes)
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <avr/pgmspace.h> // For PROGMEM

// --- Configuration Constants ---
// Hardware Pins (Ensure these match your wiring!)
const int LATCH_PIN = 8;  // Shift Register Latch (STCP)
const int CLOCK_PIN = A0; // Shift Register Clock (SHCP) (Digital 14)
const int DATA_PIN  = A2; // Shift Register Data (DS) (Digital 16)
const int buttonPins[] = {2, 3, 4, 5}; // Column buttons
const int navButtonPin = 6;           // Navigation button
const int BUZZER_PIN = 7;              // Buzzer
const int POT_PIN = A1;               // Potentiometer analog input

// LCD Configuration
const int LCD_ADDR = 0x27; // Typical I2C Address
const int LCD_COLS = 16;
const int LCD_ROWS = 2;

// LED Grid
const int NUM_COLS = 4;
const int NUM_ROWS = 4; // How many rows visible on the LED grid
const int HIT_ROW = NUM_ROWS - 1; // The row where notes are hit (bottom row)

// Game & Timing
const unsigned long NOTE_FALL_INTERVAL_BASE = 300; // Base milliseconds for note to fall one row
const unsigned long HIT_NOTE_AUDIBLE_DURATION = 150; // Duration of tone when hitting a note (ms)
float tempoMultiplier = 1.0; // Tempo adjustment (0.5x to 2.0x)
unsigned long currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE;

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;     // Milliseconds for button debounce
const unsigned long HOLD_THRESHOLD = 1000;   // Milliseconds to register a hold
const unsigned long TAP_THRESHOLD = 400;     // Max milliseconds for a tap

// --- Data Structures ---
// Represents an active note falling on the grid
struct ActiveNote {
    int col;
    int row; // Current visual row (0 = top, NUM_ROWS-1 = bottom)
    int freq;
    unsigned long duration; // Tone duration if hit
    uint16_t durationMs;  // Duration of the note in milliseconds (for buzzer)
};

// Static Array for Active Notes on Screen
const int MAX_ACTIVE_NOTES = 8; // Static array size
ActiveNote activeNotes[MAX_ACTIVE_NOTES]; // Static array
int activeNotesCount = 0;

// --- PROGMEM Song Data ---
// Structure to hold note data in PROGMEM
struct SongNote {
  unsigned long startTimeMs; // Absolute time from song start (ms) to spawn the note
  uint16_t frequency;        // Hz
  unsigned long durationMs;  // How long the note lasts (ms) - for potential future use
  uint8_t column;            // 0-3
};

// Data for Basket Case (generated from test_corrected.csv)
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
unsigned long nextNoteAbsSpawnTime = 0; // Absolute millis() time this note should spawn/play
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
void freeActiveNotes();
bool addActiveNoteFromData(int freq, int col, uint16_t durMs); // Updated prototype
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

// === SETUP ===
void setup() {
    Serial.begin(115200);
    Serial.println(F("--- Rhythm Game Starting (PROGMEM Mode) ---"));

    // --- Pin Modes ---
    pinMode(LATCH_PIN, OUTPUT);
    pinMode(CLOCK_PIN, OUTPUT);
    pinMode(DATA_PIN, OUTPUT);
    digitalWrite(LATCH_PIN, LOW); // Ensure registers clear

    for (int i = 0; i < NUM_COLS; i++) {
        pinMode(buttonPins[i], INPUT_PULLUP);
    }
    pinMode(navButtonPin, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(POT_PIN, INPUT);

    // --- Initialize LCD ---
    Wire.begin();
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print(F("Loading..."));

    // --- Initialize Game for PROGMEM song ---
    initActiveNotes();
    score = 0;
    combo = 0;
    totalPausedTime = 0;
    currentProgmemNoteIndex = 0; // Start from the first note
    nextNoteAbsSpawnTime = 0; // Reset absolute time

    // Read the very first note's data to prime the system
    if (!readNextNoteFromProgmem()) {
        Serial.println(F("ERROR: No notes found in PROGMEM song!"));
        // Handle error state? For now, just prevent playing.
    }
    // Add the first note's delay to the absolute spawn time
    // The time read is the delay *before* this note should play
    // nextNoteAbsSpawnTime += nextNoteRelativeDelay; REMOVED

    // --- Prepare Initial State ---
    // initActiveNotes(); // Already called above
    // Change state AFTER setup is complete
    changeState(PLAYING); // Start in PLAYING state
    songStartTime = millis(); // Set start time NOW
    lastNoteFallTime = songStartTime; // Initialize fall time
    stateEntryTime = songStartTime; // Initialize state entry time

    Serial.println(F("Setup complete."));
}

// === MAIN LOOP ===
void loop() {
    // --- Input Handling ---
    handleNavButton();
    handlePotentiometer();

    // --- State Machine Logic ---
    switch (currentState) {
        case PLAYING:
            // Initialize PLAYING state variables ONCE on first entry into this case
            // This initialization is now primarily handled in setup() or when resuming from PAUSE
            // if (previousState != PLAYING) { // Simplified check - if we just entered PLAYING
            //     if (previousState == PAUSED) { // Resuming from pause
            //          totalPausedTime += millis() - pauseStartTime;
            //          lastNoteFallTime += millis() - pauseStartTime; // Adjust last fall time too 
            //     } // No else needed, setup handles initial entry
            //     previousState = PLAYING; // Mark initialization as done for this entry into PLAYING state 
            // }
            runGame();
            break;
        case PAUSED:
            // Logic paused, inputs handled
            break;
        case GAME_OVER:
            // No active game logic running
            break;
    }

    // --- Output Updates ---
    updateDisplay(); // Update LCD based on current state (uses F() macro internally now)
    // Update LED grid only in relevant states
    if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
       updateLEDGrid(); // Update LEDs based on activeNotes array
    } else { // Removed IDLE, etc.
        clearLEDGrid(); // Ensure LEDs are off in other states (shouldn't be hit now)
    }

    // Small delay helps stability and reduces busy-waiting
    // Can be adjusted, but avoid long delays in PLAYING state if possible
    delay(5);
}

// === INPUT HANDLING ===

void handlePotentiometer() {
    static unsigned long lastPotReadTime = 0;
    const unsigned long POT_READ_INTERVAL = 100; // Read every 100ms to avoid excessive reads

    unsigned long now = millis();
    if (now - lastPotReadTime >= POT_READ_INTERVAL) {
        lastPotReadTime = now;

        // Read the raw value
        int potValue = analogRead(POT_PIN);

        // Map 0-1023 to 0.5 - 2.0 multiplier
        // Using float map logic: output = out_min + (output_max - out_min) * ((input - input_min) / (input_max - input_min))
        float newMultiplier = 0.5 + (2.0 - 0.5) * ( (float)potValue / 1023.0 );

        // Only update if the change is significant enough (avoids noise)
        if (abs(newMultiplier - tempoMultiplier) > 0.05) {
            tempoMultiplier = newMultiplier;
            currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier);

            // Clamp interval to prevent it from being too fast or too slow
            if (currentNoteFallInterval < 100) currentNoteFallInterval = 100; // Min interval 100ms
            if (currentNoteFallInterval > 1000) currentNoteFallInterval = 1000; // Max interval 1000ms

            //Serial.print(F("DEBUG POT: Value=")); Serial.print(potValue); // Still useful to see averaged value used
            //Serial.print(F(", Multiplier=")); Serial.print(tempoMultiplier);
            //Serial.print(F(", Interval=")); Serial.println(currentNoteFallInterval);
        }
    }
}

// === State Management ===
void changeState(GameState newState) {
    if (newState == currentState) return; // No change

    Serial.print(F("Changing state from ")); Serial.print(previousState); 
    Serial.print(F(" to ")); Serial.println(newState); 

    GameState oldState = currentState; // Store old state for logic below

    // --- Cleanup actions based on OLD state ---
    if (oldState == PLAYING) {
         noTone(BUZZER_PIN); // Stop hit sounds if any were playing
    }
    // No specific cleanup needed for PAUSED or GAME_OVER exit in this simple version

    // --- Set New State --- 
    // Ensure previousState is set BEFORE updating currentState
    previousState = oldState; // Record the state we are LEAVING
    currentState = newState;
    stateEntryTime = millis();

    // --- Initialization actions based on NEW state ---
    if (newState == PLAYING) {
        if (previousState == PAUSED) { // Resuming from pause
            unsigned long pausedDuration = millis() - pauseStartTime;
            totalPausedTime += pausedDuration;
            lastNoteFallTime += pausedDuration; // Adjust last fall time too
            // nextNoteAbsSpawnTime += pausedDuration; REMOVED - Spawn time is absolute, doesn't need adjustment
            Serial.print(F("Resuming. Total paused time: ")); Serial.println(totalPausedTime);
        } 
        // Initialization for entering PLAYING from other states (like GAME_OVER via setup) is now handled in setup()
    } else if (newState == PAUSED) {
        Serial.println(F("DEBUG: changeState() -> Entering PAUSED setup"));
        pauseStartTime = millis();
        noTone(BUZZER_PIN); // Ensure buzzer is off when pausing
    } else if (newState == GAME_OVER) {
        Serial.println(F("GAME OVER"));
        noTone(BUZZER_PIN); // Ensure buzzer is off
        clearLEDGrid(); // Clear the grid
    }
    // Removed SONG_SELECTION, LOADING_SONG, IDLE cases

    updateDisplay(); // Update display immediately on state change
}

// === Active Note Management (Notes on Screen) ===

// Initialize the static array for active notes
void initActiveNotes() {
    freeActiveNotes(); // Ensure clean state
    activeNotesCount = 0;
    Serial.println(F("Initialized active notes array (static).")); // Use F() macro
}

// Free memory used by active notes (now just resets count)
void freeActiveNotes() {
    activeNotesCount = 0;
    Serial.println(F("Freed active notes memory (static).")); // Use F() macro
}

// Adds a note to the active display using provided data
bool addActiveNoteFromData(int freq, int col, uint16_t durMs) { // Added durMs parameter
    // Check if array is full
    if (activeNotesCount >= MAX_ACTIVE_NOTES) {
        Serial.println(F("WARN: Max active notes reached!")); // Use F() macro
        return false; // Cannot add more notes
    }

    // Add the new note
    activeNotes[activeNotesCount].col = col;
    activeNotes[activeNotesCount].row = 0; // Start at the top row
    activeNotes[activeNotesCount].freq = freq;
    // activeNotes[activeNotesCount].duration = HIT_NOTE_AUDIBLE_DURATION; // Keep or remove? Maybe unused now?
    activeNotes[activeNotesCount].durationMs = durMs; // Assign the passed duration
    activeNotesCount++;
    Serial.print(F("[ADD] i=")); Serial.print(activeNotesCount-1);
    Serial.print(F(", t=")); Serial.print(millis()); // Current game time
    Serial.print(F(", f=")); Serial.print(freq);
    Serial.print(F(", d=")); Serial.print(durMs);
    Serial.print(F(", c=")); Serial.println(col);
    return true; // Note added successfully
}

// Remove an active note by its index in the activeNotes array
void removeActiveNoteAtIndex(int index) {
    if (index < 0 || index >= activeNotesCount) return; // Invalid index

    // Shift subsequent elements down
    // No need to zero out the last element, count decreases
    for (int i = index; i < activeNotesCount - 1; i++) {
        activeNotes[i] = activeNotes[i + 1];
    }
    activeNotesCount--;
}

// === Game Logic ===

// Main function called repeatedly during PLAYING state
void runGame() {
    unsigned long now = millis();
    // Calculate effective time into the song, accounting for pauses
    unsigned long currentSongTime = now - songStartTime - totalPausedTime;

    // Spawn new visual notes based on song timing
    spawnNotes(currentSongTime);

    // Update falling position of existing visual notes
    if (now - lastNoteFallTime >= currentNoteFallInterval) {
         updateNotesFall();
         lastNoteFallTime = now;
    }

    // Check for hits/misses (plays HIT sounds)
    checkHits();

    // Check for song end condition (PROGMEM version)
    // Song ends visually when no more notes to spawn AND all notes cleared
    if (currentProgmemNoteIndex >= basketCaseSongLength && activeNotesCount == 0) { 
        Serial.println(F("Song Finished!")); 
        changeState(GAME_OVER);
        return; // Exit runGame early
    }

    // Update LED Grid
    // updateLEDGrid(); // Moved to main loop for consistency across states
}

// Spawn visual notes when their time comes
void spawnNotes(unsigned long currentSongTime) {
    // Check if it's time to spawn the *next* note we have data for
    // and if we haven't reached the end of the song data
    if (currentProgmemNoteIndex < basketCaseSongLength && currentSongTime >= nextNoteAbsSpawnTime) {
        // Spawn the note visually
        // Use the data read previously by setup() or the last call to readNextNoteFromProgmem()
        if (nextNoteFreq > 0) { // Only spawn if not a rest (freq 0)
             addActiveNoteFromData(nextNoteFreq, nextNoteColumn, nextNoteDurationMs); // Pass durationMs
             // Serial.print(F("Spawned note F=")); Serial.print(nextNoteFreq);
             // Serial.print(F(" at time ")); Serial.println(currentSongTime);
             // Serial.print(F(" (Target spawn time: ")); Serial.print(nextNoteAbsSpawnTime); Serial.println(F("))"));
        }

        // Store the absolute time this note *actually* spawned (or was scheduled to)
        unsigned long thisNoteSpawnTime = nextNoteAbsSpawnTime; 

        // Read data for the *next* note to be spawned
        if (readNextNoteFromProgmem()) {
            // nextNoteAbsSpawnTime = thisNoteSpawnTime + nextNoteRelativeDelay; REMOVED - Spawn time is now read directly from PROGMEM
            // Serial.print(F("Next note scheduled for time: ")); Serial.println(nextNoteAbsSpawnTime); 
            // Serial.print(F("  (Based on prev spawn ")); Serial.print(thisNoteSpawnTime); 
            // Serial.print(F(" + delay ")); Serial.print(nextNoteRelativeDelay); Serial.println(F("))"));
        } else {
            // No more notes left in the song (songOver is true now)
             Serial.println(F("End of song data reached."));
        }
    }
}

// Move active notes down the grid
void updateNotesFall() {
    unsigned long currentMillis = millis();
    if (currentMillis - lastNoteFallTime >= currentNoteFallInterval) {
       lastNoteFallTime = currentMillis; // Reset the timer for the next fall

        // Iterate backwards because we might remove notes
        for (int i = activeNotesCount - 1; i >= 0; i--) {
           activeNotes[i].row++; // <-- MOVE THE NOTE DOWN

           // Check if note fell off the bottom (miss)
           if (activeNotes[i].row >= NUM_ROWS) { // Note is past the hit row
               Serial.print(F("[MISS] i=")); Serial.print(i);
               Serial.print(F(", t=")); Serial.print(currentMillis);
               Serial.print(F(", r=")); Serial.print(activeNotes[i].row);
               Serial.print(F(", c=")); Serial.println(activeNotes[i].col);
               removeActiveNoteAtIndex(i); // Remove AFTER playing sound
               combo = 0; // Reset combo on miss
           }
       }
    }
}

// Check button presses against notes in the hit zone
void checkHits() {
    for (int col = 0; col < NUM_COLS; col++) {
        // Basic check if button is pressed (Active LOW)
        // Consider adding more robust debouncing if needed
        if (digitalRead(buttonPins[col]) == LOW) {
            bool hitRegistered = false;
            // Check active notes for a match in this column at the hit row
            // Iterate backwards for safe removal
            for (int i = activeNotesCount - 1; i >= 0; i--) {
                 if (activeNotes[i].col == col && activeNotes[i].row == HIT_ROW) {
                    Serial.print(F("[HIT] i=")); Serial.print(i);
                    Serial.print(F(", t=")); Serial.print(millis());
                    Serial.print(F(", f=")); Serial.print(activeNotes[i].freq);
                    Serial.print(F(", d=")); Serial.print(activeNotes[i].durationMs);
                    Serial.print(F(", r=")); Serial.print(activeNotes[i].row);
                    Serial.print(F(", c=")); Serial.println(activeNotes[i].col);
                    // Play the HIT sound (frequency and duration of the hit note)
                    tone(BUZZER_PIN, activeNotes[i].freq, activeNotes[i].durationMs); // Play hit sound for duration

                    removeActiveNoteAtIndex(i); // Remove the hit note AFTER playing sound
                    Serial.print(F("[RMV_HIT] i=")); Serial.print(i);
                    Serial.print(F(", t=")); Serial.println(millis());
                    hitRegistered = true;
                    break; // Only hit one note per column per check cycle
                }
            }
            // Optional: Penalty for pressing button when no note is there?
            // if (!hitRegistered) { combo = 0; }
        }
    }
}

// === PROGMEM Song Reading ===
bool readNextNoteFromProgmem() {
    if (currentProgmemNoteIndex >= basketCaseSongLength) {
        return false; // No more notes
    }

    // Read data for the current note index from PROGMEM
    // Use pgm_read_X_near() for data within the same segment (usually fine for arrays)
    nextNoteAbsSpawnTime = pgm_read_dword_near(&basketCaseSong[currentProgmemNoteIndex].startTimeMs); // Read start time
    nextNoteFreq = pgm_read_word_near(&basketCaseSong[currentProgmemNoteIndex].frequency);
    nextNoteDurationMs = pgm_read_dword_near(&basketCaseSong[currentProgmemNoteIndex].durationMs); // Read duration
    nextNoteColumn = pgm_read_byte_near(&basketCaseSong[currentProgmemNoteIndex].column);

    // DEBUG Print (Optional)
    // Serial.print(F("Read PROGMEM Note ")); Serial.print(currentProgmemNoteIndex); 
    // Serial.print(F(": F=")); Serial.print(nextNoteFreq);
    // Serial.print(F(", Del=")); Serial.print(nextNoteRelativeDelay);
    // Serial.print(F(", Col=")); Serial.println(nextNoteColumn);

    Serial.print(F(" DEBUG readNextNote: Dur=")); Serial.println(nextNoteDurationMs); // ADDED DEBUG

    currentProgmemNoteIndex++; // Move to the next note for the *next* call
    return true; // Successfully read a note
}

// === LED Grid Update ---
void updateLEDGrid() {
    uint16_t ledState = 0; // 16 bits for 4x4 grid

    // DEBUG: Show active notes count being processed for LEDs
    Serial.print(F("[LED] N=")); Serial.print(activeNotesCount); Serial.print(F(" { Got: "));

    // Set bits corresponding to active note positions
    for (int i = 0; i < activeNotesCount; i++) {
        if (activeNotes[i].row >= 0 && activeNotes[i].row < NUM_ROWS) {
           int bitIndex = activeNotes[i].row * NUM_COLS + activeNotes[i].col;
            if(bitIndex >= 0 && bitIndex < 16) { // Ensure valid index for 16 LEDs
                bitSet(ledState, bitIndex);
                 // DEBUG: Show row/col being added to LED state
                 Serial.print(F(" (")); Serial.print(activeNotes[i].row);
                 Serial.print(F(",")); Serial.print(activeNotes[i].col);
                 Serial.print(F(")"));
            }
        }
    }
    Serial.println(F(" }")); // DEBUG: End LED note list

    // Send data to shift registers (Original Order: High byte first)
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF); // High byte (Rows 2/3)
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);        // Low byte (Rows 0/1)
    digitalWrite(LATCH_PIN, HIGH);
}

// Helper to turn off all LEDs
void clearLEDGrid() {
     digitalWrite(LATCH_PIN, LOW);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     digitalWrite(LATCH_PIN, HIGH);
}

// === Input Handling ---

// State variables for nav button
byte navButtonState = HIGH;
byte lastRawNavButtonState = HIGH; // Use raw state for debounce timing
unsigned long navButtonDebounceTime = 0;
unsigned long navButtonPressStartTime = 0;
bool navButtonHeld = false;

void handleNavButton() {
    byte reading = digitalRead(navButtonPin);
    unsigned long now = millis();

    // Debounce Logic
    if (reading != lastRawNavButtonState) {
        navButtonDebounceTime = now; // Reset debounce timer on change
    }
    lastRawNavButtonState = reading;

    if ((now - navButtonDebounceTime) > DEBOUNCE_DELAY) {
        // Debounced state is stable
        if (reading != navButtonState) {
            navButtonState = reading; // Update the stable debounced state

            if (navButtonState == LOW) { // Button Pressed Edge
                navButtonPressStartTime = now;
                navButtonHeld = false;
                Serial.println(F("Nav Button Pressed")); // Use F() macro
            } else { // Button Released Edge
                Serial.println(F("Nav Button Released")); // Use F() macro
                unsigned long pressDuration = now - navButtonPressStartTime;

                if (!navButtonHeld && pressDuration < TAP_THRESHOLD) {
                    // --- TAP ACTION --- 
                    Serial.println(F("Nav Button Tapped")); // Use F() macro
                    if (currentState == PLAYING) {
                        changeState(PAUSED);
                    } else if (currentState == PAUSED) {
                        changeState(PLAYING);
                    } else if (currentState == GAME_OVER) {
                         setup(); // Tap to restart game from Game Over
                    }
                }
                // Reset hold flag on release
                navButtonHeld = false;
            }
        }
    }

    // Check for Hold Action (using stable debounced state)
    if (navButtonState == LOW && !navButtonHeld) {
        if (now - navButtonPressStartTime >= HOLD_THRESHOLD) {
            navButtonHeld = true;
            // --- HOLD ACTION --- 
            Serial.println(F("Nav Button Held")); // Use F() macro
             if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
                  setup(); // Hold action = return to game
             }
        }
    }
}

// === Display Updates (Using F() macro) ===

void updateDisplay() {
    // Simple check to update only if state changed? More complex diffing needed for full optimization.
    // For now, update based on state.
    switch (currentState) {
        case PLAYING:         updateDisplayPlaying(); break;
        case PAUSED:          updateDisplayPaused(); break;
        case GAME_OVER:       updateDisplayGameOver(); break;
    }
}

void updateDisplayPlaying() {
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    snprintf(buffer, sizeof(buffer), "Score: %-8d", score);
    lcd.print(buffer);

    lcd.setCursor(0, 1);
    snprintf(buffer, sizeof(buffer), "Combo: %-8d", combo);
    lcd.print(buffer);
}

void updateDisplayPaused() {
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- PAUSED --    ")); // Use F() macro

    lcd.setCursor(0, 1);
    snprintf(buffer, sizeof(buffer), "Tempo: %.2fx     ", tempoMultiplier);
    lcd.print(buffer);
}

void updateDisplayGameOver() {
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- GAME OVER -- ")); // Use F() macro

    lcd.setCursor(0, 1);
    snprintf(buffer, sizeof(buffer), "Score: %-8d", score);
    lcd.print(buffer);
}
