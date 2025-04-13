#include <Arduino.h>
#include <math.h>
#include <stdlib.h> // For malloc, realloc, free
#include <SPI.h>    // For SD card
#include <SD.h>     // For SD card
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- Configuration Constants ---
// Hardware Pins
const int LATCH_PIN = 10; // Shift Register Latch (ST_CP)
const int CLOCK_PIN = 13; // Shift Register Clock (SH_CP) - Conflicts with default SPI SCK! Remap if needed.
const int DATA_PIN = 11;  // Shift Register Data (DS) - Conflicts with default SPI MOSI! Remap if needed.
const int SD_CS_PIN = 9;  // SD Card Chip Select pin (Choose an available digital pin, NOT 10, 11, 12, 13 if using default SPI)
const int buttonPins[] = {2, 3, 4, 5}; // Column buttons
const int navButtonPin = 6;           // Navigation button
const int buzzerPin = 7;              // Buzzer
const int POT_PIN = A1;               // Potentiometer analog input

// *** IMPORTANT SPI PIN NOTE ***
// Default SPI pins on Arduino Uno/Nano are:
// MOSI: 11
// MISO: 12
// SCK:  13
// SS (used for CS): 10 (often default, but we are using SD_CS_PIN)
// YOUR CURRENT SHIFT REGISTER PINS (11, 13) CONFLICT!
// You MUST either:
// 1. Remap LATCH_PIN, CLOCK_PIN, DATA_PIN to other available digital pins.
// 2. Use a software SPI library if your hardware setup demands these specific pins for the shift register.
// This code *assumes* you have remapped the shift register pins or are using a board where these pins don't conflict (like Mega).
// For demonstration, I'll keep the original pin numbers but add this warning. Ensure your wiring matches non-conflicting pins.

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
float tempoMultiplier = 1.0; // Tempo adjustment (0.5x to 2.0x)
unsigned long currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE;

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;     // Milliseconds for button debounce
const unsigned long HOLD_THRESHOLD = 1000;   // Milliseconds to register a hold
const unsigned long TAP_THRESHOLD = 400;     // Max milliseconds for a tap

// SD Card & Songs
const int MAX_SONGS = 10;    // Max number of songs to list
const int MAX_FILENAME_LEN = 13; // Max length for 8.3 filenames + null terminator
char songFiles[MAX_SONGS][MAX_FILENAME_LEN];
int numSongs = 0;
int selectedSongIndex = 0;
File currentSongFile;

// --- Data Structures ---
// Represents a note within a song file (timing relative to song start)
struct SongNote {
    int freq;
    unsigned long duration; // How long the tone plays if hit
    int col;
    unsigned long spawnTime; // Milliseconds from song start when this note should appear at the top
};

// Represents an active note falling on the grid
struct ActiveNote {
    int col;
    int row; // Current visual row (0 = top, NUM_ROWS-1 = bottom)
    int freq;
    unsigned long duration; // Tone duration if hit
    int songNoteIndex; // Index in the main songNotes array (optional, for reference)
    // 'active' flag is implicitly true if it's in the activeNotes array
};

// Dynamic Array for Active Notes on Screen
ActiveNote* activeNotes = NULL;
int activeNotesCount = 0;
int activeNotesCapacity = 0;

// Dynamic Array for Notes Loaded from Song File
SongNote* songNotes = NULL;
int totalSongNotes = 0;
int songNotesCapacity = 0; // Only needed if loading dynamically, pre-calculating is better

// --- Game State ---
enum GameState {
    IDLE,            // Initial state, SD initializing
    SONG_SELECTION,  // Scrolling through songs
    LOADING_SONG,    // Reading CSV from SD
    PLAYING,
    PAUSED,
    GAME_OVER
};
GameState currentState = IDLE;
unsigned long stateEntryTime = 0; // Time when the current state was entered

// --- Game Variables ---
int score = 0;
int combo = 0;
unsigned long songStartTime = 0;   // millis() when the song playback started
unsigned long pauseStartTime = 0;    // millis() when pause began
unsigned long totalPausedTime = 0; // Total time spent paused during the song
unsigned long lastNoteFallTime = 0; // millis() when notes last moved down
int nextSongNoteIndex = 0;       // Index of the next note to spawn from songNotes

// --- Hardware Objects ---
LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);

// --- Function Prototypes ---
void changeState(GameState newState);
void updateDisplay();
void updateDisplayIdle();
void updateDisplaySongSelection();
void updateDisplayLoading();
void updateDisplayPlaying();
void updateDisplayPaused();
void updateDisplayGameOver();
void listSongs();
bool loadSong(const char* filename);
void freeSongData();
void initActiveNotes();
void freeActiveNotes();
void addActiveNote(const SongNote &sn, int songIndex);
void removeActiveNoteAtIndex(int index);
void updateNotesFall();
void spawnNotes();
void checkHits();
void updateLEDGrid();
void handleNavButton();
void handlePotentiometer();
int getFrequencyFromMIDI(int midiNote); // Kept for potential future use

// === SETUP ===
void setup() {
    Serial.begin(115200); // Use a faster baud rate
    Serial.println("Starting Rhythm Game...");

    // --- Pin Modes ---
    // Shift registers - **REMEMBER PIN CONFLICTS WITH SPI**
    pinMode(LATCH_PIN, OUTPUT);
    pinMode(CLOCK_PIN, OUTPUT);
    pinMode(DATA_PIN, OUTPUT);
    digitalWrite(LATCH_PIN, LOW); // Ensure registers are clear initially

    // Buttons (Internal Pullups)
    for (int i = 0; i < NUM_COLS; i++) {
        pinMode(buttonPins[i], INPUT_PULLUP);
    }
    pinMode(navButtonPin, INPUT_PULLUP);

    // Other Hardware
    pinMode(buzzerPin, OUTPUT);
    pinMode(POT_PIN, INPUT); // Potentiometer is an input

    // --- Initialize LCD ---
    Wire.begin(); // Needed for I2C
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print("Initializing...");

    // --- Initialize SD Card ---
    Serial.print("Initializing SD card...");
    pinMode(SD_CS_PIN, OUTPUT);       // Set CS pin as output
    digitalWrite(SD_CS_PIN, HIGH); // Deselect card initially

    if (!SD.begin(SD_CS_PIN)) {
        Serial.println(" initialization failed!");
        lcd.clear();
        lcd.print("SD Card Error!");
        // Enter a permanent error state or retry logic?
        while (true); // Halt on critical error
    }
    Serial.println(" initialization done.");
    lcd.clear();
    lcd.print("SD OK.");
    delay(500);


    // --- Initial Game State ---
    listSongs(); // Find available songs
    if (numSongs > 0) {
       changeState(SONG_SELECTION);
    } else {
        lcd.clear();
        lcd.print("No Songs Found!");
         // Stay in a modified IDLE state showing the error
         currentState = IDLE; // Explicitly IDLE, but showing error
         // Optional: Add logic to retry SD scan on nav button press?
    }

    initActiveNotes(); // Initialize the dynamic array for on-screen notes
}

// === MAIN LOOP ===
void loop() {
    // --- Input Handling ---
    handleNavButton();     // Check state of the navigation button
    handlePotentiometer(); // Check state of the potentiometer

    // --- State Machine Logic ---
    switch (currentState) {
        case IDLE:
            // Usually waiting for SD init or showing errors
            // Could add a "Press NAV to Scan SD" feature here
            break;

        case SONG_SELECTION:
            // Potentiometer handled in handlePotentiometer()
            // Nav button handled in handleNavButton() to start loading
            break;

        case LOADING_SONG:
            // This state is brief, just shows "Loading..."
            // Actual loading happens when transitioning *into* this state (in changeState or handleNavButton)
            // If loading takes time, could show progress?
            break;

        case PLAYING:
            runGame();
            break;

        case PAUSED:
            // Game logic is halted, handled by state check in runGame() implicitly
            // Potentiometer can change tempo (handled in handlePotentiometer)
            // Nav button can resume (handled in handleNavButton)
            break;

        case GAME_OVER:
            // Nav button handled in handleNavButton() to return to menu
            break;
    }

    // --- Output Updates ---
    updateDisplay(); // Update LCD based on current state
    if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
       updateLEDGrid(); // Update LEDs based on activeNotes array
    } else if (currentState == SONG_SELECTION) {
        // Optional: Could add a simple LED pattern for song selection
        // clearLEDGrid(); // Example
    } else {
        // Optional: Turn off LEDs or show idle pattern
        // clearLEDGrid(); // Example
    }


    delay(10); // Small delay to prevent busy-waiting and allow inputs to settle
}

// === State Management ===
void changeState(GameState newState) {
    // Cleanup previous state if necessary
    // (e.g., free memory when leaving GAME_OVER or PLAYING)
    if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
        if (newState == SONG_SELECTION || newState == IDLE) {
             freeSongData();
             freeActiveNotes();
             initActiveNotes(); // Re-init for next game
        }
    }
     if (currentState == PAUSED && newState == PLAYING) {
        // Adjust song timing for the time spent paused
        totalPausedTime += millis() - pauseStartTime;
    }


    currentState = newState;
    stateEntryTime = millis(); // Record when we entered this state
    Serial.print("Changed state to: ");
    Serial.println(newState); // Debugging

    // Actions to take upon entering the new state
    if (newState == PLAYING) {
        score = 0;
        combo = 0;
        nextSongNoteIndex = 0;
        songStartTime = millis();
        lastNoteFallTime = songStartTime; // Start falling immediately
        totalPausedTime = 0;
        activeNotesCount = 0; // Clear any notes left from previous attempt (if any)
        tempoMultiplier = 1.0; // Reset tempo for new song
        currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE / tempoMultiplier;
        Serial.println("Starting Song Playback");
    } else if (newState == PAUSED) {
        pauseStartTime = millis();
        noTone(buzzerPin); // Ensure buzzer stops if paused mid-note
    } else if (newState == GAME_OVER) {
        noTone(buzzerPin);
        // Display final score etc. (handled in updateDisplay)
    } else if (newState == SONG_SELECTION) {
        selectedSongIndex = 0; // Start selection at the first song
    } else if (newState == LOADING_SONG) {
        // Loading happens *before* calling changeState in handleNavButton usually
    } else if (newState == IDLE) {
        // Free resources if coming from another state unexpectedly
        freeSongData();
        freeActiveNotes();
        initActiveNotes();
    }

    updateDisplay(); // Update display immediately on state change
}


// === SD Card and Song Loading ===

// Scans the root of the SD card for .CSV files
void listSongs() {
    numSongs = 0;
    File root = SD.open("/");
    if (!root) {
        Serial.println("Error opening SD root!");
        return;
    }
    root.rewindDirectory();

    while (numSongs < MAX_SONGS) {
        File entry = root.openNextFile();
        if (!entry) {
            // No more files
            break;
        }
        const char* name = entry.name();
        // Check if it's a file and ends with .csv (case-insensitive)
        if (!entry.isDirectory() && strlen(name) >= 4 &&
            (strcasecmp(name + strlen(name) - 4, ".csv") == 0 ||
             strcasecmp(name + strlen(name) - 4, ".CSV") == 0) )
        {
             Serial.print("Found song: "); Serial.println(name);
            strncpy(songFiles[numSongs], name, MAX_FILENAME_LEN - 1);
            songFiles[numSongs][MAX_FILENAME_LEN - 1] = '\0'; // Ensure null termination
            numSongs++;
        }
        entry.close();
    }
    root.close();
    Serial.print("Found "); Serial.print(numSongs); Serial.println(" songs.");
}

// Reads a CSV song file and populates the songNotes array
bool loadSong(const char* filename) {
    freeSongData(); // Clear any previous song data first

    currentSongFile = SD.open(filename, FILE_READ);
    if (!currentSongFile) {
        Serial.print("Error opening song: "); Serial.println(filename);
        return false;
    }
    Serial.print("Loading song: "); Serial.println(filename);

    // --- First Pass: Count notes to allocate memory ---
    totalSongNotes = 0;
    unsigned long currentSpawnTime = 0; // Keep track of absolute time
    char lineBuffer[64]; // Buffer for reading lines
    int lineIndex = 0;

    while (currentSongFile.available()) {
        int readCount = currentSongFile.readBytesUntil('\n', lineBuffer, sizeof(lineBuffer) - 1);
        lineBuffer[readCount] = '\0'; // Null terminate

        // Basic check for non-empty line and potential comment lines
        if (readCount > 0 && lineBuffer[0] != '#' && lineBuffer[0] != '\r' && lineBuffer[0] != '\n') {
             totalSongNotes++;
        }
    }
    Serial.print("Counted notes: "); Serial.println(totalSongNotes);

    if (totalSongNotes == 0) {
        Serial.println("No notes found in file.");
        currentSongFile.close();
        return false; // Or handle as an empty song?
    }

    // --- Allocate memory ---
    songNotesCapacity = totalSongNotes; // Exact size
    songNotes = (SongNote*)malloc(songNotesCapacity * sizeof(SongNote));
    if (!songNotes) {
        Serial.println("Failed to allocate memory for song notes!");
        currentSongFile.close();
        totalSongNotes = 0;
        return false;
    }
    Serial.println("Memory allocated for song notes.");

    // --- Second Pass: Read notes into the allocated array ---
    currentSongFile.seek(0); // Go back to the start of the file
    int noteIndex = 0;
    currentSpawnTime = 0; // Reset spawn time for actual loading

    while (currentSongFile.available() && noteIndex < totalSongNotes) {
         int readCount = currentSongFile.readBytesUntil('\n', lineBuffer, sizeof(lineBuffer) - 1);
         lineBuffer[readCount] = '\0';

         if (readCount > 0 && lineBuffer[0] != '#' && lineBuffer[0] != '\r' && lineBuffer[0] != '\n') {
             // Parse the line: freq,duration,col
             char* token;
             token = strtok(lineBuffer, ",\n\r"); // Use comma, newline, carriage return as delimiters
             if (token == NULL) continue; // Skip malformed line
             int freq = atoi(token);

             token = strtok(NULL, ",\n\r");
             if (token == NULL) continue; // Skip malformed line
             unsigned long relativeDuration = atol(token); // This is the *delay* until this note spawns

             token = strtok(NULL, ",\n\r");
             if (token == NULL) continue; // Skip malformed line
             int col = atoi(token);

             // Store the note
             songNotes[noteIndex].freq = freq;
             songNotes[noteIndex].duration = 150; // ** TODO: Duration should maybe be *in* the CSV? Hardcoding for now.** How long tone plays on hit.
             songNotes[noteIndex].col = constrain(col, 0, NUM_COLS - 1); // Ensure valid column
             songNotes[noteIndex].spawnTime = currentSpawnTime;

             // Update the absolute spawn time for the *next* note
             currentSpawnTime += relativeDuration; // Add the delay specified in the CSV

            // Serial.print("Loaded Note "); Serial.print(noteIndex);
            // Serial.print(": Freq="); Serial.print(songNotes[noteIndex].freq);
            // Serial.print(", Col="); Serial.print(songNotes[noteIndex].col);
            // Serial.print(", Spawn="); Serial.println(songNotes[noteIndex].spawnTime);

             noteIndex++;
         }
    }

    currentSongFile.close();
    Serial.print("Successfully loaded "); Serial.print(noteIndex); Serial.println(" notes.");
    totalSongNotes = noteIndex; // Update count in case file ended early etc.

    return noteIndex > 0;
}


// Free memory used by the loaded song data
void freeSongData() {
    if (songNotes != NULL) {
        free(songNotes);
        songNotes = NULL;
        totalSongNotes = 0;
        songNotesCapacity = 0;
        Serial.println("Freed song data memory.");
    }
}

// === Active Note Management (Notes on Screen) ===

// Initialize the dynamic array for active notes
void initActiveNotes() {
    freeActiveNotes(); // Make sure it's clean first
    activeNotesCapacity = 10; // Initial capacity
    activeNotesCount = 0;
    activeNotes = (ActiveNote*)malloc(activeNotesCapacity * sizeof(ActiveNote));
    if (!activeNotes) {
       Serial.println("FATAL: Failed to allocate initial active notes memory!");
       while(1); // Halt
    }
     Serial.println("Initialized active notes array.");
}

// Free memory used by active notes
void freeActiveNotes() {
    if (activeNotes != NULL) {
        free(activeNotes);
        activeNotes = NULL;
        activeNotesCount = 0;
        activeNotesCapacity = 0;
        Serial.println("Freed active notes memory.");
    }
}

// Add a note (from the loaded song) to the active display
void addActiveNote(const SongNote &sn, int songIndex) {
    if (activeNotesCount >= activeNotesCapacity) {
        // Double the capacity
        activeNotesCapacity *= 2;
        ActiveNote* newNotes = (ActiveNote*)realloc(activeNotes, activeNotesCapacity * sizeof(ActiveNote));
        if (!newNotes) {
             Serial.println("ERROR: Failed to reallocate active notes memory!");
             // Try to continue with existing capacity? Or crash?
             // For now, just don't add the note if realloc fails
             return;
        }
        activeNotes = newNotes;
        Serial.print("Resized active notes capacity to: "); Serial.println(activeNotesCapacity);
    }
    // Add the new note
    activeNotes[activeNotesCount].col = sn.col;
    activeNotes[activeNotesCount].row = 0; // Start at the top row
    activeNotes[activeNotesCount].freq = sn.freq;
    activeNotes[activeNotesCount].duration = sn.duration;
    activeNotes[activeNotesCount].songNoteIndex = songIndex;
    activeNotesCount++;

    // Serial.print("Added active note. Count: "); Serial.println(activeNotesCount);
}

// Remove an active note by its index in the activeNotes array
void removeActiveNoteAtIndex(int index) {
    if (index < 0 || index >= activeNotesCount) return; // Invalid index

    // Shift subsequent elements down
    for (int i = index; i < activeNotesCount - 1; i++) {
        activeNotes[i] = activeNotes[i + 1];
    }
    activeNotesCount--;
    // Serial.print("Removed active note. Count: "); Serial.println(activeNotesCount);

    // Optional: Shrink capacity if count gets very low (e.g., less than capacity/4)
    // Not implemented here to avoid frequent reallocations.
}


// === Game Logic ===

// Main function called repeatedly during PLAYING state
void runGame() {
    unsigned long now = millis();
    unsigned long currentSongTime = now - songStartTime - totalPausedTime; // Effective time into the song

    // 1. Spawn new notes based on song timing
    spawnNotes(currentSongTime);

    // 2. Update falling position of existing notes
    if (now - lastNoteFallTime >= currentNoteFallInterval) {
         updateNotesFall();
         lastNoteFallTime = now;
    }

    // 3. Check for hits/misses
    checkHits();

    // 4. Check for song end condition
    if (nextSongNoteIndex >= totalSongNotes && activeNotesCount == 0) {
        Serial.println("Song Finished!");
        changeState(GAME_OVER);
    }
}


// Checks the preloaded songNotes array and spawns notes onto the grid
void spawnNotes(unsigned long currentSongTime) {
    // Check if there are more notes in the song and if it's time for the next one
    while (nextSongNoteIndex < totalSongNotes && currentSongTime >= songNotes[nextSongNoteIndex].spawnTime) {
         Serial.print("Spawning note index: "); Serial.print(nextSongNoteIndex);
         Serial.print(" at time "); Serial.println(currentSongTime);
         addActiveNote(songNotes[nextSongNoteIndex], nextSongNoteIndex);
         nextSongNoteIndex++;
    }
}

// Move active notes down the grid
void updateNotesFall() {
    // Iterate backwards because we might remove notes
    for (int i = activeNotesCount - 1; i >= 0; i--) {
        activeNotes[i].row++;

        // Check if note fell off the bottom (miss)
        if (activeNotes[i].row >= NUM_ROWS) { // Note is past the hit row
            Serial.print("Note missed! Index: "); Serial.println(i);
            removeActiveNoteAtIndex(i);
            combo = 0; // Reset combo on miss
            // Add miss penalty?
        }
    }
     // Serial.println("Updated note fall positions.");
}

// Check button presses against notes in the hit zone
void checkHits() {
    // Iterate through columns/buttons
    for (int col = 0; col < NUM_COLS; col++) {
        // Check if button is pressed (Active LOW)
        // Add debounce here if buttons are bouncy
        if (digitalRead(buttonPins[col]) == LOW) {
            bool hitRegistered = false;
            // Check active notes for a match in this column at the hit row
            // Iterate backwards for safe removal
            for (int i = activeNotesCount - 1; i >= 0; i--) {
                 // Check column AND row
                 if (activeNotes[i].col == col && activeNotes[i].row == HIT_ROW) {
                    Serial.print("HIT! Col: "); Serial.print(col); Serial.print(", Note Index: "); Serial.println(i);
                    score += 100 + (combo * 10); // Score bonus for combo
                    combo++;
                    tone(buzzerPin, activeNotes[i].freq, activeNotes[i].duration); // Play note tone
                    removeActiveNoteAtIndex(i); // Remove the hit note
                    hitRegistered = true;
                    // Only allow one hit per button press per check cycle
                    // If multiple notes are perfectly stacked, this hits the lowest one.
                    break;
                }
            }
             // Optional: Penalty for pressing button when no note is there?
             // if (!hitRegistered) { combo = 0; } // Uncomment to reset combo on wrong press
        }
    }
}

// --- LED Grid Update ---
void updateLEDGrid() {
    uint16_t ledState = 0; // 16 bits for 4x4 grid

    // Set bits corresponding to active note positions
    for (int i = 0; i < activeNotesCount; i++) {
        // Map (row, col) to linear index (assuming row 0 is top, row 3 is bottom)
        // Check bounds carefully
        if (activeNotes[i].row >= 0 && activeNotes[i].row < NUM_ROWS) {
           int bitIndex = activeNotes[i].row * NUM_COLS + activeNotes[i].col;
            // Make sure bitIndex is within 0-15 for uint16_t
            if(bitIndex >= 0 && bitIndex < 16) {
               bitSet(ledState, bitIndex);
            }
        }
    }

     // Add highlight for the hit row (e.g., blink or slightly dimmer?) - Optional
     // Example: Briefly flash the hit row LEDs maybe?
     // for (int c = 0; c < NUM_COLS; c++) {
     //    int bitIndex = HIT_ROW * NUM_COLS + c;
     //    if (bitIndex >= 0 && bitIndex < 16) {
            // Toggle bit? Or ensure it's set?
            // if ((millis() / 200) % 2 == 0) bitSet(ledState, bitIndex); // Simple flashing
     //    }
     // }


    // Send data to shift registers
    // **ASSUMES SHIFT REGISTER PINS ARE CORRECTLY MAPPED AND NOT CONFLICTING WITH SPI**
    digitalWrite(LATCH_PIN, LOW);
    // Shift out MSB first for common anode, LSB first for common cathode? Check your wiring.
    // Assuming MSB first: send high byte (bits 8-15), then low byte (bits 0-7)
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);
    digitalWrite(LATCH_PIN, HIGH);

    // Serial.print("LED State: 0b"); Serial.println(ledState, BIN); // Debug binary representation
}

// Helper to turn off all LEDs
void clearLEDGrid() {
     digitalWrite(LATCH_PIN, LOW);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0);
     digitalWrite(LATCH_PIN, HIGH);
}


// --- Input Handling ---

// State variables for nav button
byte navButtonState = HIGH;         // Current debounced state
byte lastNavButtonState = HIGH;   // Previous state
unsigned long navButtonPressTime = 0; // When button was initially pressed
bool navButtonHeld = false;         // Flag if hold threshold was reached

void handleNavButton() {
    byte reading = digitalRead(navButtonPin);
    unsigned long now = millis();

    // Basic Debounce
    if (reading != lastNavButtonState) {
        // Reset debounce timer - simple version, better libraries exist
        delay(DEBOUNCE_DELAY); // Blocking delay - okay for simple input, avoid in time-critical loops if possible
        reading = digitalRead(navButtonPin); // Read again after delay
    }

    // State Change Detection
    if (reading != navButtonState) {
        navButtonState = reading;

        if (navButtonState == LOW) { // Button Pressed
            navButtonPressTime = now;
            navButtonHeld = false;
             Serial.println("Nav Button Pressed");
        } else { // Button Released
             Serial.println("Nav Button Released");
            unsigned long pressDuration = now - navButtonPressTime;

            if (!navButtonHeld) { // Only register tap if hold didn't happen
                if (pressDuration < TAP_THRESHOLD) {
                    // --- TAP ACTION ---
                     Serial.println("Nav Button Tapped");
                    if (currentState == SONG_SELECTION && numSongs > 0) {
                        changeState(LOADING_SONG);
                        updateDisplay(); // Show "Loading..." immediately
                        if (loadSong(songFiles[selectedSongIndex])) {
                            changeState(PLAYING);
                        } else {
                            // Loading failed, go back to selection
                            changeState(SONG_SELECTION);
                            // Display error message?
                            lcd.clear();
                            lcd.print("Load Failed!");
                            delay(1000);
                        }
                    } else if (currentState == PLAYING) {
                        changeState(PAUSED);
                    } else if (currentState == PAUSED) {
                        changeState(PLAYING);
                    } else if (currentState == GAME_OVER) {
                        changeState(SONG_SELECTION); // Go back to song list
                    }
                }
            }
            // Reset hold flag on release regardless
            navButtonHeld = false;
        }
    }

    // Check for Hold Action (while button is still pressed LOW)
    if (navButtonState == LOW && !navButtonHeld) {
        if (now - navButtonPressTime >= HOLD_THRESHOLD) {
            navButtonHeld = true; // Mark as held so tap isn't registered on release
            // --- HOLD ACTION ---
             Serial.println("Nav Button Held");
             // Example: Hold from anywhere returns to song selection (acts like STOP/MENU)
             if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
                  changeState(SONG_SELECTION);
             }
             // Maybe Hold from IDLE could trigger SD Rescan?
             // else if (currentState == IDLE) { listSongs(); ... }

             // Activate Game (Hold): The structure implies activating is selecting a song.
             // If you mean Hold from IDLE should go directly to SONG_SELECTION, that's implicit now.
             // If Hold during selection should *confirm* selection, that's different - currently handled by Tap.

            // Turn Off: The request is ambiguous. Does 'turn off' mean power down (impossible via button alone)
            // or return to the main menu/idle state? Assuming return to menu.
            // This is now covered by the Hold action returning to SONG_SELECTION.

        }
    }

    lastNavButtonState = reading; // Store reading for next debounce cycle (use the raw reading here)
}


int lastPotValue = -1; // Store last read value
int lastMappedValue = -1; // Store last mapped index/tempo

void handlePotentiometer() {
    int potValue = analogRead(POT_PIN); // 0-1023

    // Reduce jitter/flicker by only acting on significant changes
    if (abs(potValue - lastPotValue) < 10) { // Threshold for change
        return;
    }
    lastPotValue = potValue;

    if (currentState == SONG_SELECTION && numSongs > 0) {
        // Map potentiometer value to song index
        int mappedIndex = map(potValue, 0, 1023, 0, numSongs); // Map might overshoot if numSongs=1, needs clamp/check
         mappedIndex = constrain(mappedIndex, 0, numSongs -1); // Ensure valid index


        if (mappedIndex != selectedSongIndex) {
            selectedSongIndex = mappedIndex;
             Serial.print("Pot selected song index: "); Serial.println(selectedSongIndex);
            updateDisplay(); // Update LCD immediately to show new selection
        }
    } else if (currentState == PAUSED) {
        // Map potentiometer value to tempo multiplier (e.g., 0.5x to 2.0x)
        // Use float map helper or do it manually
        float mappedTempo = map(potValue, 0, 1023, 50, 200) / 100.0; // Map 0-1023 to 50-200, then divide by 100 -> 0.50 to 2.00
        mappedTempo = constrain(mappedTempo, 0.5, 2.0);

        // Only update if tempo actually changes noticeably
        if (abs(mappedTempo - tempoMultiplier) > 0.05) {
            tempoMultiplier = mappedTempo;
            // Adjust the note fall interval based on the new tempo
            // Faster tempo (multiplier > 1) means shorter interval
            currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier);
            Serial.print("Tempo changed to: "); Serial.print(tempoMultiplier);
            Serial.print("x, Fall Interval: "); Serial.println(currentNoteFallInterval);
             updateDisplay(); // Update display to show new tempo while paused
        }
    }
}


// === Display Updates ===

void updateDisplay() {
    // Call the appropriate display function based on the current state
    // Could add checks to only update LCD if content has changed to reduce flicker/I2C traffic
    switch (currentState) {
        case IDLE:            updateDisplayIdle(); break;
        case SONG_SELECTION:  updateDisplaySongSelection(); break;
        case LOADING_SONG:    updateDisplayLoading(); break;
        case PLAYING:         updateDisplayPlaying(); break;
        case PAUSED:          updateDisplayPaused(); break;
        case GAME_OVER:       updateDisplayGameOver(); break;
    }
}

void updateDisplayIdle() {
    // Assuming IDLE state shows SD status or errors
    // This might already be handled during setup or error conditions.
    // Example: If setup failed, it might show "SD Card Error!"
    // If setup ok but no songs, it shows "No Songs Found!"
    // If SD ok and songs found, it transitions to SONG_SELECTION quickly.
    // So, this function might not be needed unless you add functionality to IDLE.
    // lcd.setCursor(0, 0);
    // lcd.print("System Idle     ");
    // lcd.setCursor(0, 1);
    // lcd.print("                ");
}

void updateDisplaySongSelection() {
    lcd.setCursor(0, 0);
    lcd.print("Select Song:");
    // Clear rest of line if previous text was longer
    for (int i = 12; i < LCD_COLS; i++) lcd.print(" ");

    lcd.setCursor(0, 1);
    if (numSongs > 0) {
        // Display filename, potentially scrolling if too long
        char displayBuffer[LCD_COLS + 1];
        snprintf(displayBuffer, sizeof(displayBuffer), "%d/%d %s",
                 selectedSongIndex + 1, numSongs, songFiles[selectedSongIndex]);
        lcd.print(displayBuffer);
        // Clear rest of line
        for (int i = strlen(displayBuffer); i < LCD_COLS; i++) lcd.print(" ");
    } else {
        lcd.print("No Songs Found! "); // Ensure padding clears previous text
    }
}


void updateDisplayLoading() {
    lcd.setCursor(0, 0);
    lcd.print("Loading Song... ");
    lcd.setCursor(0, 1);
    if (numSongs > 0 && selectedSongIndex < numSongs) { // Check bounds
       lcd.print(songFiles[selectedSongIndex]);
       // Clear rest of line
       for (int i = strlen(songFiles[selectedSongIndex]); i < LCD_COLS; i++) lcd.print(" ");
    } else {
       lcd.print("                "); // Clear line if selection invalid
    }
}

void updateDisplayPlaying() {
    // Display Score and Combo
    char buffer[LCD_COLS + 1];

    lcd.setCursor(0, 0);
    snprintf(buffer, sizeof(buffer), "Score: %-8d", score); // Pad score area
    lcd.print(buffer);

    lcd.setCursor(0, 1);
    snprintf(buffer, sizeof(buffer), "Combo: %-8d", combo); // Pad combo area
    lcd.print(buffer);
}

void updateDisplayPaused() {
    char buffer[LCD_COLS + 1];

    lcd.setCursor(0, 0);
    lcd.print("--- PAUSED ---  ");

    lcd.setCursor(0, 1);
    // Display current tempo setting
    snprintf(buffer, sizeof(buffer), "Tempo: %.2fx     ", tempoMultiplier);
    lcd.print(buffer);
}

void updateDisplayGameOver() {
    char buffer[LCD_COLS + 1];

    lcd.setCursor(0, 0);
    lcd.print("--- GAME OVER ---");

    lcd.setCursor(0, 1);
    snprintf(buffer, sizeof(buffer), "Score: %-8d", score); // Pad score area
    lcd.print(buffer);
}

