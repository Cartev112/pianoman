#include <Arduino.h>
#include <math.h>
#include <stdlib.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Initialize LCD (0x27 is the typical I2C address, adjust if needed)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Add to existing pin definitions
const int LCD_SDA = A4;  // Arduino UNO's I2C data pin
const int LCD_SCL = A5;  // Arduino UNO's I2C clock pin




// ----------------------------------------------------------------
// Hardware Configuration
// ----------------------------------------------------------------
// 74HC595 shift register control pins
const int LATCH_PIN = 10;  // ST_CP (latch)
const int CLOCK_PIN = 13;  // SH_CP (clock)
const int DATA_PIN  = 11;  // DS (data)

// LED grid resolution: 4 columns × 4 rows (16 LEDs)
const int NUM_COLS = 4;
const int NUM_ROWS = 4;
const int TOTAL_LEDS = NUM_COLS * NUM_ROWS;  // 16

// Four pushbuttons (one per column) for note hits
const int buttonPins[NUM_COLS] = {2, 3, 4, 5};
// One navigation button (to start/reset the game)
const int navButtonPin = 6;
// Buzzer pin for tone output
const int buzzerPin = 7;

// Note spawn interval (milliseconds)
const unsigned long NOTE_SPAWN_INTERVAL = 200;
unsigned long lastSpawnTime = 0;

// ----------------------------------------------------------------
// Game State & Scoring
// ----------------------------------------------------------------
enum GameState { MENU, PLAYING, GAME_OVER };
GameState currentState = MENU;
int score = 0;
int combo = 0;

// ----------------------------------------------------------------
// Note Data Structure & Dynamic Array Management
// ----------------------------------------------------------------
struct Note {
  int col;    // Column (0 to NUM_COLS-1)
  int row;    // Row on the LED grid (3 = top, 0 = bottom)
  bool active;
  int freq;   // Tone frequency (computed from a “MIDI” note value)
};

Note* notes = NULL;  // Dynamic array for active notes
int notesCount = 0;
int notesCapacity = 0;

void initNotes() {
  notesCapacity = 10;
  notesCount = 0;
  notes = (Note*)malloc(notesCapacity * sizeof(Note));
}

void addNote(const Note &n) {
  if (notesCount >= notesCapacity) {
    notesCapacity *= 2;
    notes = (Note*)realloc(notes, notesCapacity * sizeof(Note));
  }
  notes[notesCount++] = n;
}

void removeNoteAtIndex(int index) {
  if (index < 0 || index >= notesCount) return;
  for (int i = index; i < notesCount - 1; i++) {
    notes[i] = notes[i + 1];
  }
  notesCount--;
}

// ----------------------------------------------------------------
// Helper: MIDI-to-Frequency Conversion
// ----------------------------------------------------------------
// Uses the standard formula: frequency = 440 * 2^((midiNote - 69)/12)
int getFrequencyFromMIDI(int midiNote) {
  return int(440.0 * pow(2.0, (midiNote - 69) / 12.0));
}

// ----------------------------------------------------------------
// Spawn a New Note
// ----------------------------------------------------------------
// Chooses a random MIDI note between 60 and 72, maps it to one of the 4 columns,
// and sets its starting row to the top (row NUM_ROWS - 1).
void spawnNote() {
  int midiNote = random(60, 73);  // Random MIDI note between 60 and 72
  Note n;
  n.col = midiNote % NUM_COLS;    // Map to one of 4 columns (0–3)
  n.row = 0;           // Start at the top (row 3)
  n.active = true;
  
  n.freq = getFrequencyFromMIDI(midiNote);
  addNote(n);
  Serial.print("Spawned note at row: ");
  Serial.print(notes[notesCount].row);
  Serial.print(", col: ");
  Serial.println(notes[notesCount].col);
  lastSpawnTime = millis();
}

// ----------------------------------------------------------------
// Update Note Positions (Falling Logic)
// ----------------------------------------------------------------
void updateNotes() {
    Serial.println("Updating Notes:");
    for (int i = notesCount - 1; i >= 0; i--) {
        if (notes[i].active) {
            Serial.print("  Before: Note at row ");
            Serial.print(notes[i].row);
            Serial.print(", col ");
            Serial.println(notes[i].col);
            
            notes[i].row++; // Move note down
            
            Serial.print("  After: Note at row ");
            Serial.print(notes[i].row);
            Serial.print(", col ");
            Serial.println(notes[i].col);

            if (notes[i].row > NUM_ROWS) {
                Serial.print("Removing note at index ");
                Serial.print(i);
                Serial.print(" (was at row ");
                Serial.print(notes[i].row);
                Serial.println(")");
                removeNoteAtIndex(i);
                combo = 0; // Reset combo on miss
            }
        }
    }
}
// ----------------------------------------------------------------
// Check for Hits (Button Presses)
// ----------------------------------------------------------------
// If a note reaches the bottom row (row 0) and the corresponding button is
// pressed (active-low), it is considered a hit.
void checkHits() {
    // Add debug output
    Serial.println("Checking for hits...");
    
    for (int i = notesCount - 1; i >= 0; i--) {
        if (notes[i].active) {
            // Debug print current note position
            Serial.print("Note at row ");
            Serial.print(notes[i].row);
            Serial.print(", col ");
            Serial.println(notes[i].col);
            
            // Check if note is in the hit zone (bottom row = NUM_ROWS - 1)
            if (notes[i].row == NUM_ROWS - 1) {
                int btnPin = buttonPins[notes[i].col];
                // Debug button state
                Serial.print("Checking button at col ");
                Serial.print(notes[i].col);
                Serial.print(" (pin ");
                Serial.print(btnPin);
                Serial.print(") - State: ");
                Serial.println(digitalRead(btnPin));
                
                if (digitalRead(btnPin) == LOW) {  // Button is pressed
                    Serial.println("HIT!");
                    score += 100 + (combo * 10);
                    combo++;
                    tone(buzzerPin, notes[i].freq, 100);
                    removeNoteAtIndex(i);
                    
                    // Debug scoring
                    Serial.print("New score: ");
                    Serial.print(score);
                    Serial.print(" Combo: ");
                    Serial.println(combo);
                }
            }
        }
    }
}

// ----------------------------------------------------------------
// Update the LED Grid via the Shift Registers
// ----------------------------------------------------------------
// We represent the 4×4 grid as a 16‑bit variable. Bit indices are assigned in
// row‑major order (bit index = row * NUM_COLS + col), with row 0 as the bottom.
uint16_t ledState = 0;
void updateLEDGrid() {
    ledState = 0;
    
    // First, set bits for all active notes
    for (int i = 0; i < notesCount; i++) {
        if (notes[i].active) {
            int index = notes[i].row * NUM_COLS + notes[i].col;
            bitSet(ledState, index);
            
            // Debug: Print when we set a bit
            Serial.print("Setting LED bit at index: ");
            Serial.print(index);
            Serial.print(" (row: ");
            Serial.print(notes[i].row);
            Serial.print(", col: ");
            Serial.print(notes[i].col);
            Serial.println(")");
        }
    }
    
    // Debug: Print the full LED state
    Serial.print("LED State: 0x");
    Serial.println(ledState, HEX);
    
    // Output to shift registers - modified to ensure correct byte order
    digitalWrite(LATCH_PIN, LOW);
    // Send high byte first
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (ledState >> 8) & 0xFF);
    // Then low byte
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, ledState & 0xFF);
    digitalWrite(LATCH_PIN, HIGH);
}

void updateDisplay() {
    lcd.setCursor(7, 0);
    lcd.print("    ");  // Clear previous score
    lcd.setCursor(7, 0);
    lcd.print(score);
    
    lcd.setCursor(7, 1);
    lcd.print("    ");  // Clear previous combo
    lcd.setCursor(7, 1);
    lcd.print(combo);
}

// ----------------------------------------------------------------
// Main Game Logic (PLAYING State)
// ----------------------------------------------------------------
void runGame() {
  // First, update existing notes and check for hits.
  updateLEDGrid();
   // This moves each note down by one row.
  checkHits();
  updateNotes(); 
  

  // Now, spawn a new note if the interval has passed.
  if (millis() - lastSpawnTime >= NOTE_SPAWN_INTERVAL) {
    spawnNote();
    // Do NOT immediately call updateNotes() here, so that the new note stays at row 3 for one full cycle.
  }
  //Serial.print("Score: ");
  //Serial.println(score);
  updateDisplay();
}

// ----------------------------------------------------------------
// UI: MENU and GAME OVER States
// ----------------------------------------------------------------
void showMenu() {
  // Flash all LEDs on and off to indicate MENU.
  digitalWrite(LATCH_PIN, LOW);
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0xFF);
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0xFF);
  digitalWrite(LATCH_PIN, HIGH);
  delay(300);
  digitalWrite(LATCH_PIN, LOW);
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0x00);
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0x00);
  digitalWrite(LATCH_PIN, HIGH);
  delay(300);
  // If the navigation button is pressed, start the game.
  if (digitalRead(navButtonPin) == LOW) {
    delay(200); // Debounce delay
    currentState = PLAYING;
    initNotes();
    score = 0;
    combo = 0;
  }
}

void showGameOver() {
  // Flash a game-over pattern.
  for (int i = 0; i < 3; i++) {
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0xFF);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0xFF);
    digitalWrite(LATCH_PIN, HIGH);
    delay(150);
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0x00);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, 0x00);
    digitalWrite(LATCH_PIN, HIGH);
    delay(150);
  }
  if (digitalRead(navButtonPin) == LOW) {
    delay(200); // Debounce delay
    free(notes);
    notes = NULL;
    notesCount = 0;
    notesCapacity = 0;
    currentState = MENU;
  }
}

// ----------------------------------------------------------------
// Arduino Setup & Main Loop
// ----------------------------------------------------------------
void setup() {
  Serial.begin(9600);
  
  // Set shift register control pins as outputs
  pinMode(LATCH_PIN, OUTPUT);
  pinMode(CLOCK_PIN, OUTPUT);
  pinMode(DATA_PIN, OUTPUT);
  
  // Set up pushbuttons (using internal pull-ups)
  for (int i = 0; i < NUM_COLS; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }
  pinMode(navButtonPin, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  
  randomSeed(analogRead(A0));
  currentState = MENU;

  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Score: 0");
  lcd.setCursor(0, 1);
  lcd.print("Combo: 0");

}

void loop() {
  if (currentState == MENU) {
    showMenu();
  } else if (currentState == PLAYING) {
    runGame();
    if (score >= 1000) {  // Simple game-over condition
      currentState = GAME_OVER;
    }
  } else if (currentState == GAME_OVER) {
    showGameOver();
  }
  delay(100);
}
