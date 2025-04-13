#include <Arduino.h>
#include <math.h>
#include <stdlib.h> // For malloc, realloc, free
#include <SPI.h>    // For SD card
#include <SD.h>     // For SD card
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- Configuration Constants ---
// Hardware Pins
const int LATCH_PIN = 8;  // Shift Register Latch (STCP) - MOVED from 10
const int CLOCK_PIN = A0; // Shift Register Clock (SHCP) - MOVED from 13 (A0 is Digital 14)
const int DATA_PIN  = A2; // Shift Register Data (DS) - MOVED from 11 (A2 is Digital 16)
const int SD_CS_PIN = 9;  // SD Card Chip Select pin (Leave as 9)
const int buttonPins[] = {2, 3, 4, 5}; // Column buttons (Keep)
const int navButtonPin = 6;           // Navigation button (Keep)
const int buzzerPin = 7;              // Buzzer (Ensure wiring matches!)
const int POT_PIN = A1;               // Potentiometer analog input (Ensure wiring matches!)


// *** IMPORTANT SPI PIN NOTE ***
// Default SPI pins on Arduino Uno/Nano are: MOSI: 11, MISO: 12, SCK: 13, SS: 10
// YOUR CURRENT SHIFT REGISTER PINS (11, 13) CONFLICT!
// ** YOU MUST REMAP LATCH_PIN, CLOCK_PIN, DATA_PIN TO OTHER PINS (e.g., 8, 12, 7 or others) **
// This code *ASSUMES* you have remapped the shift register pins. Wiring must match!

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
const unsigned long MUSIC_NOTE_AUDIBLE_DURATION = 200; // Default duration of background music tones (ms) - Adjust as needed!
float tempoMultiplier = 1.0; // Tempo adjustment (0.5x to 2.0x)
unsigned long currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE;

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;     // Milliseconds for button debounce
const unsigned long HOLD_THRESHOLD = 1000;   // Milliseconds to register a hold
const unsigned long TAP_THRESHOLD = 400;     // Max milliseconds for a tap

// SD Card & Songs
const int MAX_SONGS = 5;    // Reduced Max number of songs to list (SAVE SRAM)
const int MAX_FILENAME_LEN = 13; // Max length for 8.3 filenames + null terminator
char songFiles[MAX_SONGS][MAX_FILENAME_LEN];
int numSongs = 0;
int selectedSongIndex = 0;
File currentSongFile; // File object for the currently open song

// --- Data Structures ---
// REMOVED SongNote struct - we read on demand

// Represents an active note falling on the grid
struct ActiveNote {
    int col;
    int row; // Current visual row (0 = top, NUM_ROWS-1 = bottom)
    int freq;
    unsigned long duration; // Tone duration if hit (use HIT_NOTE_AUDIBLE_DURATION)
    // songNoteIndex removed as we don't store the whole song
};

// Dynamic Array for Active Notes on Screen
ActiveNote* activeNotes = NULL;
int activeNotesCount = 0;
int activeNotesCapacity = 0;
const int INITIAL_ACTIVE_NOTES_CAPACITY = 8; // Reduced initial capacity (SAVE SRAM)

// REMOVED Globals related to pre-loaded songNotes array
// SongNote* songNotes = NULL;
// int totalSongNotes = 0;
// int songNotesCapacity = 0;

// --- Game State ---
enum GameState {
    IDLE,            // Initial state, SD initializing
    SONG_SELECTION,  // Scrolling through songs
    LOADING_SONG,    // Opening SD file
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

// --- NEW: Variables for On-Demand SD Reading ---
// Holds details of the NEXT note to be processed (read from SD)
unsigned long nextNoteAbsSpawnTime = 0; // Absolute millis() time this note should spawn/play
int           nextNoteFreq = 0;
int           nextNoteCol = 0;
unsigned long nextNoteRelativeDelay = 0; // The delay value read from the CSV for this note
bool          songHasMoreNotes = false; // Flag if there are more notes to read from file

// --- NEW: Variables for Background Music Playback ---
unsigned long musicNoteEndTime = 0; // millis() timestamp when the current background note should end
bool          musicPlaying = false; // Flag to indicate if a background note is currently playing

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
// void freeSongData(); // Removed
void initActiveNotes();
void freeActiveNotes();
// void addActiveNote(const SongNote &sn, int songIndex); // Removed
bool addActiveNoteFromData(int freq, int col); // Modified
void removeActiveNoteAtIndex(int index);
void updateNotesFall();
void spawnNotes(unsigned long currentSongTime); // Modified
void updateMusicPlayback(unsigned long currentSongTime); // Added/Modified
bool readNextNoteFromFile(); // Added
void checkHits();
void updateLEDGrid();
void clearLEDGrid();
void handleNavButton();
void handlePotentiometer();
int getFrequencyFromMIDI(int midiNote); // Kept for potential future use

// === SETUP ===
void setup() {
    Serial.begin(115200);
    Serial.println(F("--- Rhythm Game Starting ---")); // Use F() macro

    // --- Pin Modes ---
    // Shift registers - **REMEMBER PIN CONFLICTS WITH SPI - REMAP THESE!**
    Serial.println(F("WARNING: Ensure Shift Reg pins (10,11,13) are remapped!"));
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
    pinMode(POT_PIN, INPUT);

    // --- Initialize LCD ---
    Wire.begin();
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print(F("Initializing...")); // Use F() macro

    // --- Initialize SD Card ---
    Serial.print(F("Initializing SD card... ")); // Use F() macro
    pinMode(SD_CS_PIN, OUTPUT);       // Set CS pin as output (Pin 9 used)
    digitalWrite(SD_CS_PIN, HIGH);    // Deselect card initially

    if (!SD.begin(SD_CS_PIN)) {
        Serial.println(F(" FAIL!")); // Use F() macro
        lcd.clear();
        lcd.print(F("SD Card Error!")); // Use F() macro
        while (true); // Halt on critical error
    }
    Serial.println(F(" OK")); // Use F() macro
    lcd.clear();
    lcd.print(F("SD OK.")); // Use F() macro
    delay(500);

    // --- Initial Game State ---
    listSongs(); // Find available songs
    if (numSongs > 0) {
       changeState(SONG_SELECTION);
    } else {
        lcd.clear();
        lcd.print(F("No Songs Found!")); // Use F() macro
        currentState = IDLE; // Stay IDLE, showing error
    }

    initActiveNotes(); // Initialize the dynamic array for on-screen notes
}

// === MAIN LOOP ===
void loop() {
    // --- Input Handling ---
    handleNavButton();
    handlePotentiometer();

    // --- State Machine Logic ---
    switch (currentState) {
        case PLAYING:
            runGame();
            break;
        case PAUSED:
            // Logic paused, inputs handled
            break;
        case IDLE:
        case SONG_SELECTION:
        case LOADING_SONG:
        case GAME_OVER:
            // No active game logic running
            break;
    }

    // --- Output Updates ---
    updateDisplay(); // Update LCD based on current state (uses F() macro internally now)
    if (currentState == PLAYING || currentState == PAUSED || currentState == GAME_OVER) {
       updateLEDGrid(); // Update LEDs based on activeNotes array
    } else if (currentState == SONG_SELECTION) {
        clearLEDGrid(); // Ensure LEDs are off during selection
    } else {
        clearLEDGrid(); // Ensure LEDs are off in other states
    }

    // Small delay helps stability and reduces busy-waiting
    // Can be adjusted, but avoid long delays in PLAYING state if possible
    delay(5);
}

// === State Management ===
void changeState(GameState newState) {
    Serial.print(F("Changing state from ")); Serial.print(currentState); // Use F() macro
    Serial.print(F(" to ")); Serial.println(newState); // Use F() macro

    // --- Cleanup actions based on OLD state ---
    if (currentState == PLAYING || currentState == PAUSED) {
        noTone(buzzerPin); // Stop any sound when leaving play/pause
        musicPlaying = false;
        if (newState != PLAYING && newState != PAUSED) { // If leaving playback modes entirely
             if (currentSongFile) {
                 currentSongFile.close(); // Close the song file
                 Serial.println(F("Closed song file.")); // Use F() macro
             }
        }
    }
     if (currentState == GAME_OVER && (newState == SONG_SELECTION || newState == IDLE)) {
         // Clean up active notes from previous game if transition allows
         freeActiveNotes();
         initActiveNotes(); // Re-init for next game
     }

    // --- Setup actions based on NEW state ---
    GameState previousState = currentState;
    currentState = newState;
    stateEntryTime = millis();

    if (newState == PLAYING) {
        if (previousState != PAUSED) { // Reset only if NOT resuming from pause
            score = 0;
            combo = 0;
            songStartTime = millis();
            lastNoteFallTime = songStartTime;
            totalPausedTime = 0;
            activeNotesCount = 0; // Clear visual notes
            tempoMultiplier = 1.0; // Reset tempo for new song
            currentNoteFallInterval = NOTE_FALL_INTERVAL_BASE / tempoMultiplier;

            // Reset On-Demand Reading State
            // loadSong should have already read the first note's data
            // Need to reset the absolute time calculation basis
             nextNoteAbsSpawnTime = 0; // Reset absolute time base before reading first note in loadSong
             // Re-call loadSong? No, loadSong happens before state change.
             // Reset music playback state
             musicPlaying = false;
             musicNoteEndTime = songStartTime; // Sync with song start

             Serial.println(F("Starting Song Playback (Reset)")); // Use F() macro

        } else { // Resuming from PAUSE
             totalPausedTime += millis() - pauseStartTime;
             // Adjust music end time if a note was playing
             if (musicPlaying) {
                 musicNoteEndTime += (millis() - pauseStartTime);
             }
             Serial.println(F("Resuming Song Playback")); // Use F() macro
        }

    } else if (newState == PAUSED) {
        pauseStartTime = millis();
        // noTone handled in state exit check
    } else if (newState == GAME_OVER) {
        // noTone handled in state exit check
    } else if (newState == SONG_SELECTION) {
        selectedSongIndex = 0; // Start selection at the first song
    } else if (newState == LOADING_SONG) {
         // loadSong is called *before* this state usually
         // Display handled by updateDisplayLoading
    } else if (newState == IDLE) {
         // Cleanup if entered unexpectedly
        if (currentSongFile) currentSongFile.close();
        freeActiveNotes();
        initActiveNotes();
    }

    updateDisplay(); // Update display immediately on state change
}


// === SD Card and Song Listing ===

// Scans the root of the SD card for .CSV files
void listSongs() {
    numSongs = 0;
    File root = SD.open("/");
    if (!root) {
        Serial.println(F("Error opening SD root!")); // Use F() macro
        return;
    }
    root.rewindDirectory();

    Serial.println(F("Scanning for songs (.csv)...")); // Use F() macro
    while (numSongs < MAX_SONGS) {
        File entry = root.openNextFile();
        if (!entry) break; // No more files

        const char* name = entry.name();
        // Check if it's a file and ends with .csv (case-insensitive)
        if (!entry.isDirectory() && strlen(name) >= 4 &&
            (strcasecmp(name + strlen(name) - 4, ".csv") == 0 ||
             strcasecmp(name + strlen(name) - 4, ".CSV") == 0) )
        {
             Serial.print(F("  Found: ")); Serial.println(name); // Use F() macro
            strncpy(songFiles[numSongs], name, MAX_FILENAME_LEN - 1);
            songFiles[numSongs][MAX_FILENAME_LEN - 1] = '\0'; // Ensure null termination
            numSongs++;
        }
        entry.close();
    }
    root.close();
    Serial.print(F("Found ")); Serial.print(numSongs); Serial.println(F(" songs.")); // Use F() macro
}

// === On-Demand Song Loading & Reading ===

// Opens the song file and reads the very first note's details.
// Returns true if successful, false on error.
bool loadSong(const char* filename) {
    if (currentSongFile) { // Close previous file if open
        currentSongFile.close();
    }

    currentSongFile = SD.open(filename, FILE_READ);
    if (!currentSongFile) {
        Serial.print(F("Error opening song: ")); Serial.println(filename); // Use F() macro
        songHasMoreNotes = false;
        return false;
    }
    Serial.print(F("Loading song: ")); Serial.println(filename); // Use F() macro

    currentSongFile.seek(0); // Ensure we are at the start

    // --- Prime the pump: Read the *first* note's data ---
    nextNoteAbsSpawnTime = 0; // Reset absolute time base for the new song
    songHasMoreNotes = readNextNoteFromFile(); // Read data into nextNote... variables

    if (!songHasMoreNotes) {
        Serial.println(F("Song file seems empty or unreadable!")); // Use F() macro
        currentSongFile.close();
        return false;
    }

    Serial.println(F("First note details loaded. Ready to play.")); // Use F() macro
    return true; // File opened, first note details loaded
}

// Reads the next valid note line from the currently open song file.
// Updates the `nextNote...` global variables.
// Returns true if a note was read, false if EOF or error.
// CSV Format assumed: freq,relative_delay_ms,col
bool readNextNoteFromFile() {
    if (!currentSongFile || !currentSongFile.available()) {
        return false; // No file or end of file reached
    }

    char lineBuffer[64]; // Buffer for one line
    while (currentSongFile.available()) {
        int readCount = currentSongFile.readBytesUntil('\n', lineBuffer, sizeof(lineBuffer) - 1);
        lineBuffer[readCount] = '\0';

        if (readCount <= 0) continue; // Skip potentially empty lines/EOF issues

        // Trim leading/trailing whitespace (simple version)
        char *start = lineBuffer;
        while(isspace(*start)) start++;
        if(*start == 0 || *start == '#') continue; // Skip empty or comment lines

        // Parse the line: freq,relative_delay,col
        char* token;
        token = strtok(start, ",\n\r"); // Use comma, newline, carriage return as delimiters
        if (token == NULL) continue; // Skip malformed line
        int freq = atoi(token);

        token = strtok(NULL, ",\n\r");
        if (token == NULL) continue; // Skip malformed line
        unsigned long relativeDelay = atol(token); // Delay SINCE THE PREVIOUS NOTE SPAWNED

        token = strtok(NULL, ",\n\r");
        if (token == NULL) continue; // Skip malformed line
        int col = atoi(token);

        // --- Update the globals for the note we JUST read ---
        nextNoteFreq = freq;
        nextNoteCol = constrain(col, 0, NUM_COLS - 1);
        nextNoteRelativeDelay = relativeDelay; // Store the delay from CSV

        // Calculate the ABSOLUTE spawn time for this note
        // nextNoteAbsSpawnTime was the time of the *previous* note read. Add the new delay.
        nextNoteAbsSpawnTime = nextNoteAbsSpawnTime + nextNoteRelativeDelay;

        // Serial.print(F("Read next: F=")); Serial.print(nextNoteFreq);
        // Serial.print(F(" Col=")); Serial.print(nextNoteCol);
        // Serial.print(F(" RelDelay=")); Serial.print(nextNoteRelativeDelay);
        // Serial.print(F(" AbsSpawn=")); Serial.println(nextNoteAbsSpawnTime);

        return true; // Successfully read and processed a note line
    }

    return false; // End of file reached without finding a valid note line
}


// Removed freeSongData() function


// === Active Note Management (Notes on Screen) ===

// Initialize the dynamic array for active notes
void initActiveNotes() {
    freeActiveNotes(); // Ensure clean state
    activeNotesCapacity = INITIAL_ACTIVE_NOTES_CAPACITY; // Use reduced initial capacity
    activeNotesCount = 0;
    activeNotes = (ActiveNote*)malloc(activeNotesCapacity * sizeof(ActiveNote));
    if (!activeNotes) {
       Serial.println(F("FATAL: Failed to allocate active notes memory!")); // Use F() macro
       while(1); // Halt
    }
     Serial.println(F("Initialized active notes array.")); // Use F() macro
}

// Free memory used by active notes
void freeActiveNotes() {
    if (activeNotes != NULL) {
        free(activeNotes);
        activeNotes = NULL;
        activeNotesCount = 0;
        activeNotesCapacity = 0;
        Serial.println(F("Freed active notes memory.")); // Use F() macro
    }
}

// Adds a note to the active display using provided data
bool addActiveNoteFromData(int freq, int col) {
    if (activeNotesCount >= activeNotesCapacity) {
        // Double the capacity
        int newCapacity = activeNotesCapacity * 2;
        ActiveNote* newNotes = (ActiveNote*)realloc(activeNotes, newCapacity * sizeof(ActiveNote));
        if (!newNotes) {
             Serial.println(F("ERROR: Failed to reallocate active notes memory!")); // Use F() macro
             return false; // Failed to add note
        }
        activeNotes = newNotes;
        activeNotesCapacity = newCapacity;
        Serial.print(F("Resized active notes capacity to: ")); Serial.println(activeNotesCapacity); // Use F() macro
    }
    // Add the new note
    activeNotes[activeNotesCount].col = col;
    activeNotes[activeNotesCount].row = 0; // Start at the top row
    activeNotes[activeNotesCount].freq = freq;
    activeNotes[activeNotesCount].duration = HIT_NOTE_AUDIBLE_DURATION; // Use fixed duration for hit sound
    activeNotesCount++;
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

    // 1. Update background music playback (reads ahead internally)
    updateMusicPlayback(currentSongTime);

    // 2. Spawn new VISUAL notes based on song timing (reads ahead internally)
    spawnNotes(currentSongTime);

    // 3. Update falling position of existing VISUAL notes
    if (now - lastNoteFallTime >= currentNoteFallInterval) {
         updateNotesFall();
         lastNoteFallTime = now;
    }

    // 4. Check for hits/misses (plays HIT sounds)
    checkHits();

    // 5. Check for song end condition
    // Song ends visually when no more notes to spawn AND all notes cleared
    if (!songHasMoreNotes && activeNotesCount == 0) {
        Serial.println(F("Song Finished!")); // Use F() macro
        // Add a small delay to let the last music note finish playing?
        unsigned long finalNoteEndTime = musicNoteEndTime; // Capture end time before state change potentially stops tone
        unsigned long timeToWait = (finalNoteEndTime > now) ? (finalNoteEndTime - now) : 0;
        if (timeToWait > 0 && timeToWait < 500) { // Avoid excessively long waits
             delay(timeToWait);
        }
        changeState(GAME_OVER);
    }
}

// Spawns visual notes onto the grid if it's time
void spawnNotes(unsigned long currentSongTime) {
    // Check if it's time to spawn the PRE-READ visual note
    if (songHasMoreNotes && currentSongTime >= nextNoteAbsSpawnTime) {
        // Serial.print(F("Spawning visual note at time ")); Serial.println(currentSongTime); // Use F() macro

        // --- Add the active note using the pre-read data ---
        addActiveNoteFromData(nextNoteFreq, nextNoteCol);

        // --- Immediately read the *next* note's info from SD ---
        songHasMoreNotes = readNextNoteFromFile(); // Load data for the note AFTER the one we just spawned

        if (!songHasMoreNotes) {
             Serial.println(F("Reached end of notes in file.")); // Use F() macro
        }
    }
}

// Updates background music playback
void updateMusicPlayback(unsigned long currentSongTime) {
    unsigned long now = millis(); // Use current time for end-time checks

    // Check if the currently playing music note should end
    if (musicPlaying && now >= musicNoteEndTime) {
        noTone(buzzerPin);
        musicPlaying = false;
    }

    // --- Check if the next music note should start ---
    // Use the same `nextNote...` variables read by `spawnNotes` / `readNextNoteFromFile`.
    // This assumes music timing aligns directly with visual note spawn times.
    if (!musicPlaying && songHasMoreNotes && currentSongTime >= nextNoteAbsSpawnTime) {

        int freq = nextNoteFreq; // Use the pre-read frequency
        unsigned long noteAudibleDuration = MUSIC_NOTE_AUDIBLE_DURATION; // Use the defined constant

        // If CSV had 4 columns (freq, delay, col, music_duration), use that instead:
        // unsigned long noteAudibleDuration = nextNoteMusicDuration; // (Requires adding parsing to readNextNoteFromFile)

        if (freq > 0) { // Play only if frequency is valid (handle rests)
            tone(buzzerPin, freq); // Start tone (non-blocking)
            musicPlaying = true;
            // Calculate absolute end time based on intended start time + audible duration
            musicNoteEndTime = (songStartTime + totalPausedTime + nextNoteAbsSpawnTime) + noteAudibleDuration;

            // Serial.print(F("Starting music note F=")); Serial.print(freq); // Use F() macro
            // Serial.print(F(" EndT=")); Serial.println(musicNoteEndTime); // Use F() macro

        } else {
            // Handle rests (freq 0) - just advance the timeline implicitly
            musicPlaying = false; // Ensure no tone is playing
            // Calculate when this "rest" ends to allow the next note check
            // A rest's "duration" is effectively determined by the *next* note's relative delay.
            // musicNoteEndTime update isn't strictly needed for rests unless tracking precise end.
            // Serial.println(F("Processing music rest")); // Use F() macro
        }

        // IMPORTANT: We do NOT read the next note here. `spawnNotes` handles reading
        // the next note after using the current one. Music playback piggybacks on this read state.
    }
}


// Move active notes down the grid
void updateNotesFall() {
    // Iterate backwards because we might remove notes
    for (int i = activeNotesCount - 1; i >= 0; i--) {
        activeNotes[i].row++;

        // Check if note fell off the bottom (miss)
        if (activeNotes[i].row >= NUM_ROWS) { // Note is past the hit row
            Serial.print(F("Note missed! Index: ")); Serial.println(i); // Use F() macro
            removeActiveNoteAtIndex(i);
            combo = 0; // Reset combo on miss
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
                    // Serial.print(F("HIT! Col: ")); Serial.print(col); Serial.print(F(", Note Index: ")); Serial.println(i); // Use F() macro
                    score += 100 + (combo * 10);
                    combo++;
                    // Play the brief HIT sound (might override background music briefly)
                    tone(buzzerPin, activeNotes[i].freq, activeNotes[i].duration);
                    removeActiveNoteAtIndex(i); // Remove the hit note
                    hitRegistered = true;
                    break; // Only hit one note per column per check cycle
                }
            }
            // Optional: Penalty for pressing button when no note is there?
            // if (!hitRegistered) { combo = 0; }
        }
    }
}

// --- LED Grid Update ---
void updateLEDGrid() {
    uint16_t ledState = 0; // 16 bits for 4x4 grid

    // Set bits corresponding to active note positions
    for (int i = 0; i < activeNotesCount; i++) {
        if (activeNotes[i].row >= 0 && activeNotes[i].row < NUM_ROWS) {
           int bitIndex = activeNotes[i].row * NUM_COLS + activeNotes[i].col;
            if(bitIndex >= 0 && bitIndex < 16) { // Ensure valid index for 16 LEDs
               bitSet(ledState, bitIndex);
            }
        }
    }

    // Send data to shift registers (** REMAP PINS! **)
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF); // High byte
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);        // Low byte
    digitalWrite(LATCH_PIN, HIGH);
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
                    if (currentState == SONG_SELECTION && numSongs > 0) {
                        changeState(LOADING_SONG);
                        updateDisplay(); // Show "Loading..."
                        if (loadSong(songFiles[selectedSongIndex])) { // loadSong now reads first note
                            changeState(PLAYING);
                        } else {
                            changeState(SONG_SELECTION);
                            lcd.clear(); lcd.print(F("Load Failed!")); delay(1000); // Use F() macro
                        }
                    } else if (currentState == PLAYING) {
                        changeState(PAUSED);
                    } else if (currentState == PAUSED) {
                        changeState(PLAYING);
                    } else if (currentState == GAME_OVER) {
                        changeState(SONG_SELECTION);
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
                  changeState(SONG_SELECTION); // Hold action = return to menu
             }
        }
    }
}

int lastPotValue = -1;
void handlePotentiometer() {
    int potValue = analogRead(POT_PIN); // 0-1023

    if (abs(potValue - lastPotValue) < 15) { // Increased threshold slightly
        return;
    }
    lastPotValue = potValue;

    if (currentState == SONG_SELECTION && numSongs > 0) {
        int mappedIndex = map(potValue, 0, 1023, 0, numSongs);
        mappedIndex = constrain(mappedIndex, 0, numSongs - 1);

        if (mappedIndex != selectedSongIndex) {
            selectedSongIndex = mappedIndex;
             // Serial.print(F("Pot selected song index: ")); Serial.println(selectedSongIndex); // Use F() macro - Can be noisy
            updateDisplay(); // Update LCD immediately
        }
    } else if (currentState == PAUSED) {
        float mappedTempo = map(potValue, 0, 1023, 50, 200) / 100.0; // 0.5x to 2.0x
        mappedTempo = constrain(mappedTempo, 0.5, 2.0);

        if (abs(mappedTempo - tempoMultiplier) > 0.05) {
            tempoMultiplier = mappedTempo;
            currentNoteFallInterval = (unsigned long)(NOTE_FALL_INTERVAL_BASE / tempoMultiplier);
            Serial.print(F("Tempo changed to: ")); Serial.print(tempoMultiplier); // Use F() macro
            Serial.print(F("x, Fall Interval: ")); Serial.println(currentNoteFallInterval); // Use F() macro
            updateDisplay();
        }
    }
}


// === Display Updates (Using F() macro) ===

void updateDisplay() {
    // Simple check to update only if state changed? More complex diffing needed for full optimization.
    // For now, update based on state.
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
    // Display might show SD status / No Songs message (handled elsewhere currently)
    // lcd.setCursor(0, 0); lcd.print(F("System Idle     ")); // Example
    // lcd.setCursor(0, 1); lcd.print(F("                "));
}

void updateDisplaySongSelection() {
    lcd.setCursor(0, 0);
    lcd.print(F("Select Song:    ")); // Use F() macro, pad

    lcd.setCursor(0, 1);
    if (numSongs > 0) {
        char displayBuffer[LCD_COLS + 1];
        // Make sure filename doesn't overflow buffer space with prefix
        snprintf(displayBuffer, sizeof(displayBuffer), "%d/%d ", selectedSongIndex + 1, numSongs);
        strncat(displayBuffer, songFiles[selectedSongIndex], sizeof(displayBuffer) - strlen(displayBuffer) - 1);
        lcd.print(displayBuffer);
        // Clear rest of line
        for (int i = strlen(displayBuffer); i < LCD_COLS; i++) lcd.print(" ");
    } else {
        lcd.print(F("No Songs Found! ")); // Use F() macro
    }
}


void updateDisplayLoading() {
    lcd.setCursor(0, 0);
    lcd.print(F("Loading Song... ")); // Use F() macro
    lcd.setCursor(0, 1);
    if (numSongs > 0 && selectedSongIndex >= 0 && selectedSongIndex < numSongs) { // Check bounds
       lcd.print(songFiles[selectedSongIndex]);
       for (int i = strlen(songFiles[selectedSongIndex]); i < LCD_COLS; i++) lcd.print(" ");
    } else {
       lcd.print(F("                ")); // Clear line if selection invalid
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


