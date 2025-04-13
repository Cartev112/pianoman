#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2); // Address 0x27, 16 columns, 2 rows

// Game States
enum GameState { MENU, PLAYING, GAME_OVER };
GameState currentState = MENU;

// Note System
const int NUM_COLUMNS = 4;           // 4 buttons/columns
const int NOTE_SPAWN_INTERVAL = 2000; // Spawn a note every 2 seconds
unsigned long lastSpawnTime = 0;

struct Note {
  int column;    // 0-3 (for 4 buttons)
  int row;       // 0 (bottom) to 3 (top of LCD)
  bool active;
};

Note notes[4];   // Track up to 4 active notes
int score = 0;

// Button Pins (adjust based on your wiring)
const int buttonPins[NUM_COLUMNS] = {2, 3, 4, 5};

// LCD "Rows" for Notes (simulate vertical movement)
const char* noteRows[] = {
  "                ", // Row 0 (bottom)
  "                ", // Row 1
  "                ", // Row 2
  "                "  // Row 3 (top)
};

void spawnNote() {
  for (int i = 0; i < NUM_COLUMNS; i++) {
    if (!notes[i].active) {
      notes[i].column = random(NUM_COLUMNS); // Random column (0-3)
      notes[i].row = 3;                      // Start at top
      notes[i].active = true;
      break;
    }
  }
}

void updateNotes() {
  for (int i = 0; i < NUM_COLUMNS; i++) {
    if (notes[i].active) {
      notes[i].row--; // Move note down

      // If note reaches bottom (row 0)
      if (notes[i].row < 0) {
        notes[i].active = false;
        // TODO: Deduct points if not hit
      }
    }
  }
}

void checkHits() {
  for (int i = 0; i < NUM_COLUMNS; i++) {
    if (notes[i].active && notes[i].row == 0) { // Note at bottom
      int buttonPin = buttonPins[notes[i].column];
      
      if (digitalRead(buttonPin) == LOW) { // Button pressed
        notes[i].active = false;
        score += 100;
        lcd.setCursor(7, 0);
        lcd.print(score);
        tone(8, 523, 100); // Play tone on pin 8 (C5)
      }
    }
  }
}

void drawNotes() {
  // Reset noteRows
  for (int i = 0; i < 4; i++) {
    noteRows[i] = "                ";
  }

  // Update noteRows with active notes
  for (int i = 0; i < NUM_COLUMNS; i++) {
    if (notes[i].active) {
      int col = notes[i].column;
      int row = notes[i].row;
      noteRows[row][col] = '#'; // Use '#' to represent a note
    }
  }

  // Display on LCD
  lcd.setCursor(0, 1);
  lcd.print(noteRows[0]); // Bottom row
}

void setup() {
  // Initialize LCD
  lcd.init();
  lcd.backlight();
  lcd.print("Score: 0");

  // Initialize buttons
  for (int i = 0; i < NUM_COLUMNS; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }

  // Seed random for note spawning
  randomSeed(analogRead(A0));
}

void loop() {
  switch (currentState) {
    case MENU:
      showMenu();
      break;
    case PLAYING:
      runGame();
      break;
    case GAME_OVER:
      showGameOver();
      break;
  }
}

void runGame() {
  // Spawn notes at intervals
  if (millis() - lastSpawnTime >= NOTE_SPAWN_INTERVAL) {
    spawnNote();
    lastSpawnTime = millis();
  }

  updateNotes();
  checkHits();
  drawNotes(); // Update LCD with note positions
}

