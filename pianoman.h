#ifndef PIANOMAN_H
#define PIANOMAN_H

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <vector>
#include <math.h>

// ----- LCD Setup -----
// Create an external LCD object so that only one instance exists.
extern LiquidCrystal_I2C lcd;  // (Defined in PianoTiles.cpp)

// ----- Game States -----
enum GameState { MENU, PLAYING, GAME_OVER };
extern GameState currentState;

// ----- Note System Constants -----
const int NUM_COLUMNS = 4;           // Four buttons/columns
const int NOTE_SPAWN_INTERVAL = 2000;  // For non‑MIDI random spawning (in ms)
extern unsigned long lastSpawnTime;

// ----- Button Pins -----
// Button pins for each column (adjust based on your wiring)
const int buttonPins[NUM_COLUMNS] = {2, 3, 4, 5};
// Navigation button pin (for changing game states)
const int navButtonPin = 6;

// ----- Note Structure -----
// We now include an expected hit time (in ms) based on the MIDI event timestamp.
struct Note {
  int column;             // 0 to NUM_COLUMNS-1 (for 4 buttons)
  int row;                // 0 (bottom) to 3 (top of LCD)
  bool active;
  int frequency;          // Frequency in Hz for playing sound when hit.
  unsigned long expectedHitTime; // When the note is expected to be hit (millis).
};

// Dynamic array to hold game notes.
extern std::vector<Note> notes;

// ----- MIDI Event Structure -----
// This structure holds an event parsed from a MIDI file.
struct MidiEvent {
  unsigned long timestamp; // When the event should occur (in ms from start)
  int midiNote;            // MIDI note number
  int duration;            // Duration of the note in ms (if needed)
};

// Dynamic array of MIDI events (parsed from file)
extern std::vector<MidiEvent> midiEvents;
// Index of the next MIDI event to process.
extern size_t nextMidiEventIndex;

// ----- MIDI and Note Helpers -----
// Calculate the frequency for a given MIDI note number using the formula:
// frequency = 440 * 2^((midiNote - 69)/12)
int getFrequencyFromMIDI(int midiNote);

// Converts a MIDI note into a game note, setting the expected hit time.
// For this example, the expected hit time comes directly from the MIDI event timestamp.
Note convertMIDIToGameNote(int midiNote, unsigned long eventTimestamp);

// ----- MIDI File Import Functions -----
// Stub: Load and parse a MIDI file (for example, from an SD card) and fill midiEvents.
void loadMidiFile(const char* filename);
// Process MIDI events whose timestamps have passed, adding notes to the game.
void processMidiEvents();

// ----- Game Logic Functions -----
// For non‑MIDI note spawning (if desired)
void spawnNote();

// Update note positions (move them downward).
void updateNotes();

// Check for button hits against notes at the bottom row.
void checkHits();

// Draw active notes on the LCD.
void drawNotes();

// Main game loop: handle note spawning/updating and MIDI event processing.
void runGame();

// ----- Scoring Logic -----
// Calculates points based on the difference (in ms) between the actual hit and the expected hit time.
int calculateScore(unsigned long hitTime, unsigned long expectedTime);

// Global score and combo counter.
extern int score;
extern int combo;

// ----- UI Screens -----
void showMenu();
void showGameOver();

// Optional: Check navigation button for mid-game state changes.
void checkGameStateButton();

#endif
