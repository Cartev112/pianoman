#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <avr/pgmspace.h> 
#include <Servo.h> 

// --- Configuration Constants ---
const int LATCH_PIN = 8;  
const int CLOCK_PIN = A0; 
const int DATA_PIN  = A2; 
const int buttonPins[] = {2, 3, 4, 5}; 
const int navButtonPin = 6;           
const int BUZZER_PIN = 7;           
const int SERVO_PIN = 9;            
const int POT_PIN = A1;             

// LCD Configuration
const int LCD_ADDR = 0x27; 
const int LCD_COLS = 16;
const int LCD_ROWS = 2;

// LED Grid Configuration
const int NUM_COLS = 4;
const int NUM_ROWS = 4;

// Game & Timing
const unsigned long FALL_DURATION = 1000; 
const unsigned long HIT_WINDOW_MS = 100;  
const unsigned long HIT_SOUND_DURATION_MS = 100; 
const unsigned long MISS_SOUND_DURATION_MS = 150; 
float targetTempoMultiplier = 1.0; 
float tempoMultiplier = 1.0;
const unsigned long TEMP_MISS_BUFFER = 200; 

// Button Handling
const unsigned long DEBOUNCE_DELAY = 50;   
const unsigned long HOLD_THRESHOLD = 1000; 
const unsigned long TAP_THRESHOLD = 400;   

// Metronome Configuration
const int METRONOME_LEFT_ANGLE = 45;   
const int METRONOME_RIGHT_ANGLE = 135; 
const unsigned long ORIGINAL_MS_PER_BEAT = 353; 

// --- Data Structures ---
struct ActiveNote {
    int col;
    unsigned long spawnTime; 
    int freq;
    uint16_t durationMs; 
};

const int MAX_ACTIVE_NOTES = 16; 
ActiveNote activeNotes[MAX_ACTIVE_NOTES];
int activeNotesCount = 0;

struct SongNote {
  unsigned long startTimeMs; 
  uint16_t frequency;       
  unsigned long durationMs; 
  uint8_t column;           
};

struct Song {
    const char* title;                   // Song title for the menu
    const SongNote* notes PROGMEM;       // Pointer to the PROGMEM array of notes
    const int numNotes;                  // Number of notes in this song
    const unsigned long originalMsPerBeat; // Base timing for metronome (60000 / BPM)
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
const SongNote pianomanSong[] PROGMEM = {
  { 0, 391, 618, 3 },
  { 674, 391, 281, 3 },
  { 1011, 391, 281, 3 },
  { 1348, 349, 449, 1 },
  { 1854, 329, 165, 0 },
  { 2022, 349, 165, 1 },
  { 2191, 329, 165, 0 },
  { 2360, 261, 1264, 0 },
  { 3708, 261, 281, 0 },
  { 4045, 261, 590, 0 },
  { 4719, 349, 165, 1 },
  { 4888, 349, 165, 1 },
  { 5056, 349, 281, 1 },
  { 5393, 329, 281, 0 },
  { 5730, 261, 281, 0 },
  { 6067, 261, 281, 0 },
  { 6405, 261, 165, 0 },
  { 6573, 329, 165, 0 },
  { 6742, 391, 165, 3 },
  { 6910, 523, 165, 0 },
  { 7079, 261, 281, 0 },
  { 7416, 261, 165, 0 },
  { 7584, 349, 165, 1 },
  { 7753, 523, 165, 0 },
  { 7921, 349, 165, 1 },
  { 8090, 261, 281, 0 },
  { 8427, 261, 165, 0 },
  { 8596, 391, 165, 3 },
  { 8764, 523, 165, 0 },
  { 8933, 391, 165, 3 },
  { 9101, 220, 281, 1 },
  { 9438, 195, 281, 3 },
  { 9775, 174, 281, 1 },
  { 10112, 261, 281, 0 },
  { 10449, 261, 165, 0 },
  { 10618, 329, 165, 0 },
  { 10787, 391, 165, 3 },
  { 10955, 523, 165, 0 },
  { 11124, 261, 281, 0 },
  { 11461, 261, 165, 0 },
  { 11629, 349, 165, 1 },
  { 11798, 523, 165, 0 },
  { 11966, 349, 165, 1 },
  { 12135, 261, 281, 0 },
  { 12472, 261, 165, 0 },
  { 12640, 391, 165, 3 },
  { 12809, 523, 165, 0 },
  { 12978, 391, 165, 3 },
  { 13146, 440, 281, 1 },
  { 13483, 391, 281, 3 },
  { 13820, 349, 281, 1 },
  { 14157, 391, 660, 3 },
  { 14831, 391, 281, 3 },
  { 15169, 391, 323, 3 },
  { 15506, 349, 502, 1 },
  { 16011, 329, 165, 0 },
  { 16180, 349, 165, 1 },
  { 16348, 329, 165, 0 },
  { 16517, 261, 618, 0 },
  { 17528, 195, 281, 3 },
  { 17865, 195, 281, 3 },
  { 18202, 220, 281, 1 },
  { 18539, 220, 449, 1 },
  { 19045, 261, 165, 0 },
  { 19214, 261, 281, 0 },
  { 19551, 261, 165, 0 },
  { 19719, 293, 502, 2 },
  { 20225, 293, 334, 2 },
  { 20562, 293, 1008, 2 },
  { 21573, 246, 281, 3 },
  { 21910, 391, 165, 3 },
  { 22079, 391, 165, 3 },
  { 22247, 391, 281, 3 },
  { 22584, 391, 660, 3 },
  { 23258, 349, 281, 1 },
  { 23596, 329, 281, 0 },
  { 23933, 349, 165, 1 },
  { 24101, 329, 165, 0 },
  { 24270, 349, 281, 1 },
  { 24607, 261, 165, 0 },
  { 24775, 261, 787, 0 },
  { 25618, 195, 281, 3 },
  { 25955, 220, 165, 1 },
  { 26124, 220, 165, 1 },
  { 26292, 220, 590, 1 },
  { 26966, 349, 165, 1 },
  { 27135, 349, 165, 1 },
  { 27303, 349, 281, 1 },
  { 27640, 329, 281, 0 },
  { 27978, 261, 281, 0 },
  { 28315, 261, 281, 0 },
  { 28652, 261, 165, 0 },
  { 28820, 329, 165, 0 },
  { 28989, 391, 165, 3 },
  { 29157, 523, 165, 0 },
  { 29326, 261, 281, 0 },
  { 29663, 261, 165, 0 },
  { 29831, 349, 165, 1 },
  { 30000, 523, 165, 0 },
  { 30169, 349, 165, 1 },
  { 30337, 261, 281, 0 },
  { 30674, 261, 165, 0 },
  { 30843, 391, 165, 3 },
  { 31011, 523, 165, 0 },
  { 31180, 391, 165, 3 },
  { 31348, 220, 281, 1 },
  { 31685, 195, 281, 3 },
  { 32023, 174, 281, 1 },
  { 32360, 523, 365, 0 },
  { 48905, 349, 165, 1 },
  { 49073, 329, 165, 0 },
  { 56657, 349, 165, 1 },
  { 59691, 349, 165, 1 },
  { 60028, 349, 281, 1 },
}; // End of pianoman
const SongNote thunderstruckSong[] PROGMEM = {
  { 0, 246, 113, 3 },
  { 113, 311, 75, 3 },
  { 226, 246, 75, 3 },
  { 338, 369, 75, 2 },
  { 451, 246, 75, 3 },
  { 564, 311, 75, 3 },
  { 677, 246, 75, 3 },
  { 789, 369, 75, 2 },
  { 902, 246, 75, 3 },
  { 1015, 311, 75, 3 },
  { 1128, 246, 75, 3 },
  { 1241, 369, 75, 2 },
  { 1353, 246, 75, 3 },
  { 1466, 311, 75, 3 },
  { 1579, 246, 75, 3 },
  { 1692, 369, 75, 2 },
  { 1805, 246, 75, 3 },
  { 1917, 311, 75, 3 },
  { 2030, 246, 75, 3 },
  { 2143, 369, 75, 2 },
  { 2256, 246, 75, 3 },
  { 2368, 311, 75, 3 },
  { 2481, 246, 75, 3 },
  { 2594, 369, 75, 2 },
  { 2707, 246, 75, 3 },
  { 2820, 311, 75, 3 },
  { 2932, 246, 75, 3 },
  { 3045, 369, 75, 2 },
  { 3158, 246, 75, 3 },
  { 3271, 311, 75, 3 },
  { 3383, 246, 75, 3 },
  { 3496, 369, 75, 2 },
  { 3609, 246, 75, 3 },
  { 3722, 329, 75, 0 },
  { 3835, 246, 75, 3 },
  { 3947, 391, 75, 3 },
  { 4060, 246, 75, 3 },
  { 4173, 329, 75, 0 },
  { 4286, 246, 75, 3 },
  { 4398, 391, 75, 3 },
  { 4511, 246, 75, 3 },
  { 4624, 329, 75, 0 },
  { 4737, 246, 75, 3 },
  { 4850, 391, 75, 3 },
  { 4962, 246, 75, 3 },
  { 5075, 329, 75, 0 },
  { 5188, 246, 75, 3 },
  { 5301, 391, 75, 3 },
  { 5414, 246, 75, 3 },
  { 5526, 329, 75, 0 },
  { 5639, 246, 75, 3 },
  { 5752, 391, 75, 3 },
  { 5865, 246, 75, 3 },
  { 5977, 329, 75, 0 },
  { 6090, 246, 75, 3 },
  { 6203, 391, 75, 3 },
  { 6316, 246, 75, 3 },
  { 6429, 329, 75, 0 },
  { 6541, 246, 75, 3 },
  { 6654, 391, 75, 3 },
  { 6767, 246, 75, 3 },
  { 6880, 329, 75, 0 },
  { 6992, 246, 75, 3 },
  { 7105, 391, 75, 3 },
  { 7218, 246, 75, 3 },
  { 7331, 311, 75, 3 },
  { 7444, 246, 75, 3 },
  { 7556, 369, 75, 2 },
  { 7669, 246, 75, 3 },
  { 7782, 311, 75, 3 },
  { 7895, 246, 75, 3 },
  { 8008, 369, 75, 2 },
  { 8120, 246, 75, 3 },
  { 8233, 311, 75, 3 },
  { 8346, 246, 75, 3 },
  { 8459, 369, 75, 2 },
  { 8571, 246, 75, 3 },
  { 8684, 311, 75, 3 },
  { 8797, 246, 75, 3 },
  { 8910, 369, 75, 2 },
  { 9023, 246, 75, 3 },
  { 9135, 311, 75, 3 },
  { 9248, 246, 75, 3 },
  { 9361, 369, 75, 2 },
  { 9474, 246, 75, 3 },
  { 9586, 311, 75, 3 },
  { 9699, 246, 75, 3 },
  { 9812, 369, 75, 2 },
  { 9925, 246, 75, 3 },
  { 10038, 311, 75, 3 },
  { 10150, 246, 75, 3 },
  { 10263, 369, 75, 2 },
  { 10376, 246, 75, 3 },
  { 10489, 311, 75, 3 },
  { 10602, 246, 75, 3 },
  { 10714, 369, 75, 2 },
  { 10827, 246, 75, 3 },
  { 10940, 329, 75, 0 },
  { 11053, 246, 75, 3 },
  { 11165, 391, 75, 3 },
  { 11278, 246, 75, 3 },
  { 11391, 329, 75, 0 },
  { 11504, 246, 75, 3 },
  { 11617, 391, 75, 3 },
  { 11729, 246, 75, 3 },
  { 11842, 329, 75, 0 },
  { 11955, 246, 75, 3 },
  { 12068, 391, 75, 3 },
  { 12180, 246, 75, 3 },
  { 12293, 329, 75, 0 },
  { 12406, 246, 75, 3 },
  { 12519, 391, 75, 3 },
  { 12632, 246, 75, 3 },
  { 12744, 329, 75, 0 },
  { 12857, 246, 75, 3 },
  { 12970, 391, 75, 3 },
  { 13083, 246, 75, 3 },
  { 13195, 329, 75, 0 },
  { 13308, 246, 75, 3 },
  { 13421, 391, 75, 3 },
  { 13534, 246, 75, 3 },
  { 13647, 329, 75, 0 },
  { 13759, 246, 75, 3 },
  { 13872, 391, 75, 3 },
  { 13985, 246, 75, 3 },
  { 14098, 329, 75, 0 },
  { 14211, 246, 75, 3 },
  { 14323, 391, 75, 3 },
  { 14436, 246, 75, 3 },
  { 14549, 493, 75, 3 },
  { 14662, 246, 75, 3 },
  { 14774, 440, 75, 1 },
  { 14887, 246, 75, 3 },
  { 15000, 415, 75, 0 },
  { 15113, 246, 75, 3 },
  { 15226, 440, 75, 1 },
  { 15338, 246, 75, 3 },
  { 15451, 415, 75, 0 },
  { 15564, 246, 75, 3 },
  { 15677, 369, 75, 2 },
  { 15789, 246, 75, 3 },
  { 15902, 415, 75, 0 },
  { 16015, 246, 75, 3 },
  { 16128, 329, 75, 0 },
  { 16241, 246, 75, 3 },
  { 16353, 369, 75, 2 },
  { 16466, 246, 75, 3 },
  { 16579, 311, 75, 3 },
  { 16692, 246, 75, 3 },
  { 16805, 329, 75, 0 },
  { 16917, 246, 75, 3 },
  { 17030, 311, 75, 3 },
  { 17143, 246, 75, 3 },
  { 17256, 329, 75, 0 },
  { 17368, 246, 75, 3 },
  { 17481, 311, 75, 3 },
  { 17594, 246, 75, 3 },
  { 17707, 329, 75, 0 },
  { 17820, 246, 75, 3 },
  { 17932, 311, 75, 3 },
  { 18045, 246, 75, 3 },
  { 18158, 493, 75, 3 },
  { 18271, 246, 75, 3 },
  { 18383, 440, 75, 1 },
  { 18496, 246, 75, 3 },
  { 18609, 415, 75, 0 },
  { 18722, 246, 75, 3 },
  { 18835, 440, 75, 1 },
  { 18947, 246, 75, 3 },
  { 19060, 415, 75, 0 },
  { 19173, 246, 75, 3 },
  { 19286, 369, 75, 2 },
  { 19399, 246, 75, 3 },
  { 19511, 415, 75, 0 },
  { 19624, 246, 75, 3 },
  { 19737, 329, 75, 0 },
  { 19850, 246, 75, 3 },
  { 19962, 369, 75, 2 },
  { 20075, 246, 75, 3 },
  { 20188, 311, 75, 3 },
  { 20301, 246, 75, 3 },
  { 20414, 329, 75, 0 },
  { 20526, 246, 75, 3 },
  { 20639, 311, 75, 3 },
  { 20752, 246, 75, 3 },
  { 20865, 329, 75, 0 },
  { 20977, 246, 75, 3 },
  { 21090, 311, 75, 3 },
  { 21203, 246, 75, 3 },
  { 21316, 329, 75, 0 },
  { 21429, 246, 75, 3 },
  { 21541, 311, 75, 3 },
  { 21654, 246, 75, 3 },
  { 21767, 493, 75, 3 },
  { 21880, 246, 75, 3 },
  { 21992, 440, 75, 1 },
  { 22105, 246, 75, 3 },
  { 22218, 415, 75, 0 },
  { 22331, 246, 75, 3 },
  { 22444, 440, 75, 1 },
  { 22556, 246, 75, 3 },
  { 22669, 415, 75, 0 },
  { 22782, 246, 75, 3 },
  { 22895, 369, 75, 2 },
  { 23008, 246, 75, 3 },
  { 23120, 415, 75, 0 },
  { 23233, 246, 75, 3 },
  { 23346, 329, 75, 0 },
  { 23459, 246, 75, 3 },
  { 23571, 369, 75, 2 },
  { 23684, 246, 75, 3 },
  { 23797, 311, 75, 3 },
  { 23910, 246, 75, 3 },
  { 24023, 329, 75, 0 },
  { 24135, 246, 75, 3 },
  { 24248, 311, 75, 3 },
  { 24361, 246, 75, 3 },
  { 24474, 329, 75, 0 },
  { 24586, 246, 75, 3 },
  { 24699, 311, 75, 3 },
  { 24812, 246, 75, 3 },
  { 24925, 329, 75, 0 },
  { 25038, 246, 75, 3 },
  { 25150, 311, 75, 3 },
  { 25263, 246, 75, 3 },
  { 25376, 493, 75, 3 },
  { 25489, 246, 75, 3 },
  { 25602, 440, 75, 1 },
  { 25714, 246, 75, 3 },
  { 25827, 415, 75, 0 },
  { 25940, 246, 75, 3 },
  { 26053, 440, 75, 1 },
  { 26165, 246, 75, 3 },
  { 26278, 415, 75, 0 },
  { 26391, 246, 75, 3 },
  { 26504, 369, 75, 2 },
  { 26617, 246, 75, 3 },
  { 26729, 415, 75, 0 },
  { 26842, 246, 75, 3 },
  { 26955, 329, 75, 0 },
  { 27068, 246, 75, 3 },
  { 27180, 369, 75, 2 },
  { 27293, 246, 75, 3 },
  { 27406, 311, 75, 3 },
  { 27519, 246, 75, 3 },
  { 27632, 329, 75, 0 },
  { 27744, 246, 75, 3 },
  { 27857, 311, 75, 3 },
  { 27970, 246, 75, 3 },
  { 28083, 329, 75, 0 },
  { 28195, 246, 75, 3 },
  { 28308, 311, 75, 3 },
  { 28421, 246, 75, 3 },
  { 28534, 329, 75, 0 },
  { 28647, 246, 75, 3 },
}; // End of thunderstruckSong
const SongNote wearethechampionsSong[] PROGMEM = {
    { 0, 349, 1200, 1 },
    { 1200, 329, 300, 0 },
    { 1500, 349, 300, 1 },
    { 1800, 329, 600, 0 },
    { 2400, 261, 900, 0 },
    { 3300, 220, 300, 1 },
    { 3600, 293, 600, 2 },
    { 4200, 220, 1200, 1 },
    { 6900, 261, 300, 0 },
    { 7200, 349, 1200, 1 },
    { 8400, 391, 300, 3 },
    { 8700, 440, 300, 1 },
    { 9000, 523, 600, 0 },
    { 9600, 440, 900, 1 },
    { 10500, 293, 150, 2 },
    { 10650, 329, 150, 0 },
    { 10800, 293, 900, 2 },
    { 14400, 293, 900, 2 },
    { 15300, 261, 600, 0 },
    { 15900, 293, 300, 2 },
    { 16200, 261, 900, 0 },
    { 17100, 233, 900, 2 },
    { 18000, 466, 900, 2 },
    { 18900, 440, 600, 1 },
    { 19500, 466, 300, 2 },
    { 19800, 440, 900, 1 },
    { 20700, 391, 900, 3 },
    { 21600, 440, 900, 1 },
    { 22500, 349, 600, 1 },
    { 23100, 466, 300, 2 },
    { 23400, 440, 900, 1 },
    { 24300, 349, 600, 1 },
    { 24900, 466, 294, 2 },
    { 25275, 415, 900, 0 },
    { 26100, 349, 600, 1 },
    { 26700, 466, 288, 2 },
    { 27000, 415, 900, 0 },
    { 27900, 349, 2100, 1 },
    { 30000, 311, 300, 3 },
    { 30300, 261, 300, 0 },
    { 30600, 349, 2688, 1 },
  }; // End of wearethechampionsSong

const SongNote weWillRockYouSong[] PROGMEM = {
    { 0, 293, 144, 2 },
    { 156, 329, 138, 0 },
    { 300, 329, 144, 0 },
    { 456, 293, 144, 2 },
    { 606, 329, 144, 0 },
    { 906, 329, 144, 0 },
    { 1056, 293, 144, 2 },
    { 1206, 329, 262, 0 },
    { 1506, 329, 144, 0 },
    { 1806, 293, 144, 2 },
    { 1944, 329, 144, 0 },
    { 2094, 329, 144, 0 },
    { 2244, 293, 144, 2 },
    { 2394, 329, 244, 0 },
    { 2700, 329, 144, 0 },
    { 2850, 293, 144, 2 },
    { 3006, 329, 144, 0 },
    { 3156, 293, 144, 2 },
    { 3312, 329, 144, 0 },
    { 3606, 440, 294, 1 },
    { 3900, 391, 144, 3 },
    { 4206, 391, 144, 3 },
    { 4356, 293, 144, 2 },
    { 4506, 329, 144, 0 },
    { 4806, 329, 144, 0 },
    { 4956, 329, 144, 0 },
    { 5250, 293, 144, 2 },
    { 5394, 329, 294, 0 },
    { 5844, 246, 144, 3 },
    { 6000, 329, 144, 0 },
    { 6306, 329, 144, 0 },
    { 6606, 329, 294, 0 },
    { 7206, 293, 144, 2 },
    { 7362, 293, 144, 2 },
    { 7512, 293, 144, 2 },
    { 7806, 293, 144, 2 },
    { 8106, 220, 444, 1 },
    { 8556, 195, 144, 3 },
    { 8700, 164, 144, 0 },
    { 8850, 164, 144, 0 },
    { 9294, 246, 144, 3 },
    { 9444, 293, 144, 2 },
    { 9594, 391, 594, 3 },
    { 10200, 369, 594, 2 },
    { 10800, 329, 594, 0 },
    { 11394, 293, 444, 2 },
    { 12000, 329, 144, 0 },
    { 12294, 329, 594, 0 },
    { 14406, 391, 594, 3 },
    { 14994, 369, 594, 2 },
    { 15600, 329, 594, 0 },
    { 16194, 293, 594, 2 },
    { 16806, 329, 144, 0 },
    { 17106, 329, 294, 0 },
    { 19188, 293, 150, 2 },
    { 19344, 329, 144, 0 },
    { 19494, 329, 144, 0 },
    { 19644, 293, 144, 2 },
    { 19806, 329, 219, 0 },
    { 20100, 329, 144, 0 },
    { 20394, 329, 212, 0 },
    { 20694, 329, 144, 0 },
    { 20994, 293, 144, 2 },
    { 21144, 329, 144, 0 },
    { 21306, 329, 144, 0 },
    { 21456, 293, 144, 2 },
    { 21600, 329, 212, 0 },
    { 21894, 329, 144, 0 },
    { 22050, 293, 144, 2 },
    { 22206, 329, 144, 0 },
    { 22362, 329, 150, 0 },
    { 22656, 329, 144, 0 },
    { 22806, 440, 294, 1 },
    { 23106, 391, 144, 3 },
    { 23412, 391, 144, 3 },
    { 23556, 246, 144, 3 },
    { 23706, 293, 144, 2 },
    { 24006, 329, 144, 0 },
    { 24162, 329, 144, 0 },
    { 24444, 293, 144, 2 },
    { 24600, 329, 250, 0 },
    { 25062, 164, 144, 0 },
    { 25212, 329, 275, 0 },
    { 25506, 329, 144, 0 },
    { 25806, 329, 294, 0 },
    { 26400, 293, 138, 2 },
    { 26544, 293, 144, 2 },
    { 26694, 293, 144, 2 },
    { 26994, 293, 144, 2 },
    { 27156, 293, 144, 2 },
    { 27294, 220, 444, 1 },
    { 27744, 195, 144, 3 },
    { 27888, 164, 144, 0 },
    { 28038, 164, 300, 0 },
    { 29994, 329, 594, 0 },
    { 30594, 293, 444, 2 },
    { 31206, 329, 144, 0 },
    { 31500, 329, 294, 0 },
    { 32669, 493, 169, 3 },
    { 32838, 391, 150, 3 },
    { 33150, 246, 300, 3 },
    { 34194, 369, 594, 2 },
    { 34806, 329, 594, 0 },
    { 35394, 293, 594, 2 },
    { 36006, 329, 144, 0 },
    { 36306, 329, 294, 0 },
  }; // End of weWillRockYouSong



  // Calculate the number of notes in the song array



  // --- Song Selection --- 

  const unsigned long BASKET_CASE_MS_PER_BEAT = 353; 
const unsigned long PIANO_MAN_MS_PER_BEAT = 60000 / 178; 
const unsigned long WE_WILL_ROCK_YOU_MS_PER_BEAT = 60000 / 100; 
const unsigned long WE_ARE_CHAMPIONS_MS_PER_BEAT = 1200; 
const unsigned long THUNDERSTRUCK_MS_PER_BEAT = 451;


const Song allSongs[] = {
  { "Basket Case",      basketCaseSong,        sizeof(basketCaseSong) / sizeof(SongNote),        BASKET_CASE_MS_PER_BEAT },
  { "Piano Man",        pianomanSong,          sizeof(pianomanSong) / sizeof(SongNote),          PIANO_MAN_MS_PER_BEAT },
  { "WeWillRockYou",    weWillRockYouSong,     sizeof(weWillRockYouSong) / sizeof(SongNote),     WE_WILL_ROCK_YOU_MS_PER_BEAT },
  { "Champions",        wearethechampionsSong, sizeof(wearethechampionsSong) / sizeof(SongNote), WE_ARE_CHAMPIONS_MS_PER_BEAT },
  { "Thunderstruck",    thunderstruckSong,     sizeof(thunderstruckSong) / sizeof(SongNote),     THUNDERSTRUCK_MS_PER_BEAT }
  
};

const int numSongs = sizeof(allSongs) / sizeof(Song); 
int selectedSongIndex = 0; 

// --- Global Variables ---
LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);
Servo metronomeServo;
int currentMetronomeAngle = 90; 
unsigned long lastMetronomeSwingTime = 0;

// Game State
enum GameState { OFF, MENU, PLAYING, PAUSED, GAME_OVER }; 
GameState currentState = OFF; 
GameState previousState = GAME_OVER; 
unsigned long stateEntryTime = 0;

// Timing
unsigned long songStartTime = 0;
unsigned long pauseStartTime = 0;
unsigned long totalPausedTime = 0;


// Score
int score = 0;
int combo = 0;

// PROGMEM Song Reading State
int currentProgmemNoteIndex = 0;
unsigned long nextNoteAbsSpawnTime = 0;
uint16_t nextNoteFreq = 0;
unsigned long nextNoteDurationMs = 0;
uint8_t nextNoteColumn = 0;

const SongNote* currentSongNotes = nullptr; 
int currentSongNumNotes = 0;                    
unsigned long currentOriginalMsPerBeat = 0; 


// NEW GLOBAL VARIABLE
bool forceDisplayUpdate = false; 

unsigned long pauseDisplayTime = 0; 

// --- Function Prototypes ---
// Input Handling
void handleNavButton();
void handlePotentiometer();
// State Management
void changeState(GameState newState, unsigned long timeToCapture = 0);
// Active Note Management
void initActiveNotes();
bool addActiveNoteFromData(int freq, int col, uint16_t durMs, unsigned long currentSongTime); // Added currentSongTime
void removeActiveNoteAtIndex(int index);
// Game Logic
void runGame(unsigned long currentSongTime); // Receives adjusted time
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
void updateMetronome(unsigned long currentSongTime);

// === Game Initialization ===
void initializeNewGame() {
    Serial.println(F("Initializing New Game..."));


    if (selectedSongIndex < 0 || selectedSongIndex >= numSongs) {
        Serial.print(F("ERROR: Invalid selectedSongIndex: ")); Serial.println(selectedSongIndex);

        selectedSongIndex = 0; 
    }
    Serial.print(F("Loading Song: ")); Serial.println(allSongs[selectedSongIndex].title);

    currentSongNotes = allSongs[selectedSongIndex].notes;
    currentSongNumNotes = allSongs[selectedSongIndex].numNotes;
    currentOriginalMsPerBeat = allSongs[selectedSongIndex].originalMsPerBeat;


    initActiveNotes();
    score = 0;
    combo = 0;
    totalPausedTime = 0;
    currentProgmemNoteIndex = 0; 
    nextNoteAbsSpawnTime = 0;

    if (!readNextNoteFromProgmem()) {
        lcd.clear();
        lcd.print(F("Error: No Notes"));
        // Consider changing state or handling appropriately
        return; // Prevent starting if song is empty
    }

    songStartTime = millis();
    stateEntryTime = songStartTime;
    lcd.clear();
    Serial.println(F("New Game Initialized. State -> PLAYING"));

    // Reset Metronome with potentially new tempo base
    currentMetronomeAngle = 90;
    metronomeServo.write(currentMetronomeAngle);
    lastMetronomeSwingTime = 0; // Reset swing time for new tempo
}

// === SETUP ===
void setup() {
    Serial.begin(115200);
    Serial.println(F("--- PianoMan Starting ---"));

    // Hardware Pin Setup
    pinMode(LATCH_PIN, OUTPUT);
    pinMode(CLOCK_PIN, OUTPUT);
    pinMode(DATA_PIN, OUTPUT);
    digitalWrite(LATCH_PIN, LOW); // Keep latch low initially

    for (int i = 0; i < NUM_COLS; i++) {
        pinMode(buttonPins[i], INPUT_PULLUP);
    }
    pinMode(navButtonPin, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(POT_PIN, INPUT); // Keep potentiometer input
    metronomeServo.attach(SERVO_PIN); // Attach servo
    metronomeServo.write(90); // Start centered

    // --- LED Blink Initialization --- 
    Serial.println(F("Setup: Blinking LEDs..."));
    setAllLEDs(0xFFFF); // All ON
    delay(250);        // Wait
    setAllLEDs(0x0000); // All OFF
    delay(150);        // Wait
    setAllLEDs(0xFFFF); // All ON
    delay(250);        // Wait
    setAllLEDs(0x0000); // All OFF (Leave them off)
    Serial.println(F("Setup: LED blink complete."));
    // --------------------------------


    // I2C and LCD Setup
    Wire.begin();
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print(F("System Ready"));
    delay(500); // Brief pause to show ready message

    // Initial State Setup
    currentState = OFF; // Start in OFF state
    previousState = OFF; // Set previous state appropriately
    stateEntryTime = millis();
    clearLEDGrid(); // Ensure LEDs are off
    updateDisplay(); // Show the OFF display

    Serial.println(F("Setup Complete. Entering OFF state."));
}

// === MAIN LOOP ===
void loop() {
    handleNavButton();
    handlePotentiometer(); 

    const float SMOOTHING_FACTOR = 0.1f; 
    if (abs(tempoMultiplier - targetTempoMultiplier) > 0.005f) { 
        tempoMultiplier += (targetTempoMultiplier - tempoMultiplier) * SMOOTHING_FACTOR;
    } else {

        tempoMultiplier = targetTempoMultiplier;
    }


     


    unsigned long now = millis();

   
    unsigned long rawElapsedTime = 0;
    if (now >= songStartTime) { 
        rawElapsedTime = now - songStartTime;
    }
    

    unsigned long currentSongTime = (unsigned long)((float)rawElapsedTime * tempoMultiplier);

    // --- State Machine --- 
    switch (currentState) {
        case PLAYING:
             runGame(currentSongTime);
             break; 
        case PAUSED: 
             break;
        case GAME_OVER: break;
        case OFF: break;
        case MENU: break;
    }

    

    updateDisplay();

    updateMetronome(currentSongTime); // Update metronome based on adjusted time

    // Update LEDs based on adjusted time ONLY if playing
    if (currentState == PLAYING) {
        updateLEDGrid(currentSongTime); // Pass adjusted time
    } else if (currentState == PAUSED) {

    } else { 
       clearLEDGrid();
    }
}
// === INPUT HANDLING ===
void handlePotentiometer() {
    // Read the potentiometer value
    int potValue = analogRead(POT_PIN);

    if (currentState == MENU) {

        int newIndex = map(potValue, 0, 1023, 0, numSongs);
        newIndex = constrain(newIndex, 0, numSongs - 1);


        if (newIndex != selectedSongIndex) {
            selectedSongIndex = newIndex;
            Serial.print(F("POT Menu: Val=")); Serial.print(potValue);
            Serial.print(F(" -> Index=")); Serial.println(selectedSongIndex);
        }
    } else if (currentState == PLAYING || currentState == PAUSED) {

        float newTempo = map(potValue, 0, 1023, 50, 200) / 100.0f; 
        newTempo = constrain(newTempo, 0.5f, 2.0f); 

        // Update only if the change is significant enough to avoid noise
        if (abs(newTempo - targetTempoMultiplier) > 0.05f) {
            targetTempoMultiplier = newTempo; // <<< UPDATE THE TARGET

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

    // --- Debounce Logic --- 
    if (reading != lastRawNavButtonState) {
        navButtonDebounceTime = now;
    }
    lastRawNavButtonState = reading;

    if ((now - navButtonDebounceTime) <= DEBOUNCE_DELAY) {
        return; // Not debounced yet
    }

    // --- State Change Logic (Edge Detection) ---
    if (reading != navButtonState) {
        navButtonState = reading;

        if (navButtonState == LOW) { // Button pressed
            navButtonPressStartTime = now;
            navButtonHeld = false; // Reset hold flag on new press
        } else { // Button released
            unsigned long pressDuration = now - navButtonPressStartTime;
            if (!navButtonHeld && pressDuration < TAP_THRESHOLD) { 
                // --- TAP Action --- 
                Serial.println(F("NAV: Tap Detected")); // DEBUG
                switch (currentState) {
                    case MENU:
                        changeState(PLAYING); // Select song / Start game
                        break;
                    case PLAYING:
                        changeState(PAUSED); // Call without time capture for now
                        break;
                    case PAUSED:
                        Serial.println(F("NAV: Attempting to resume from PAUSED...")); // DEBUG ADDED
                        changeState(PLAYING); // Resume game
                        break;
                    case GAME_OVER:
                        changeState(MENU); // Go back to menu
                        break;
                    case OFF:
                        // Tap does nothing in OFF state (or could go to MENU? User specified hold)
                        break;
                }
            }
             // Reset hold flag on release regardless of duration
             navButtonHeld = false; 
        }
    }

    // --- Hold Detection Logic (Level Detection) ---
    if (navButtonState == LOW && !navButtonHeld) {
        if (now - navButtonPressStartTime >= HOLD_THRESHOLD) {
            navButtonHeld = true; // Set hold flag
            Serial.println(F("NAV: Hold Detected")); // DEBUG
            // --- HOLD Action --- 
            switch (currentState) {
                case OFF:
                    changeState(MENU);
                    break;
                case MENU:
                case PLAYING:
                case PAUSED:
                case GAME_OVER:
                    changeState(OFF); // Turn off from any active/menu/end state
                    break;
            }
        }
    }
}

// === State Management ===
void changeState(GameState newState, unsigned long timeToCapture = 0) {
    if (newState == currentState) return; // No change

    GameState oldState = currentState;
    Serial.print(F("State Change: "));
    // You might want a helper function to print the enum names here for clarity
    Serial.print(oldState);
    Serial.print(F(" -> "));
    Serial.println(newState);

    // --- Actions on LEAVING the old state ---
    if (oldState == PLAYING) {
        if (metronomeServo.attached()) { // Check before detaching
             metronomeServo.detach(); 
             Serial.println(F("  Metronome detached."));
        }
    }
    if (oldState == MENU) {
        // Cleanup menu state if needed
    }

    // Update state variables
    previousState = oldState;
    currentState = newState;
    stateEntryTime = millis();

    Serial.print(F("  >>> currentState variable is now set to: ")); // DEBUG ADDED
    Serial.println(currentState);                              // DEBUG ADDED

    // --- Actions on ENTERING the new state ---
    switch (newState) {
        case OFF:
            clearLEDGrid();
            noTone(BUZZER_PIN);
            lcd.clear();
            // Power saving could be added here later
            break;
        case MENU:
            clearLEDGrid(); // Ensure grid is clear for menu
            noTone(BUZZER_PIN);
            lcd.clear();
            // Initialize menu display elements (done in updateDisplayMenu)
            break;
        case PLAYING:
            if (oldState == PAUSED) {
                // Resuming from pause
                unsigned long pauseDuration = millis() - pauseStartTime;
                songStartTime += pauseDuration;
                totalPausedTime += pauseDuration;
                Serial.print(F("  Resumed. Paused for: ")); Serial.print(pauseDuration); Serial.println(F(" ms"));
                lcd.clear(); // Explicitly clear the PAUSED display before redraw
                forceDisplayUpdate = true; // Force display to update when resuming from pause
            } else {
                // Starting a new game (from MENU or maybe GAME_OVER restart)
                initializeNewGame(); // Call the new init function
            }
            if (!metronomeServo.attached()) { // Check before attaching
                metronomeServo.attach(SERVO_PIN);
                metronomeServo.write(currentMetronomeAngle); // Set to current/initial angle
                Serial.println(F("  Metronome attached."));
            }
            lastMetronomeSwingTime = 0; // Reset swing time for new tempo
            break;
        case PAUSED:
            Serial.println(F("  >>> Entered PAUSED case inside changeState")); // DEBUG ADDED
            pauseStartTime = millis(); // Record time when pause starts
            pauseDisplayTime = timeToCapture; // Store the precise song time for display freeze
            noTone(BUZZER_PIN); // Ensure sound stops on pause
            if (metronomeServo.attached()) { // Detach servo on pause
                metronomeServo.detach();
                Serial.println(F("  Metronome detached."));
            }
            break;
        case GAME_OVER:
            clearLEDGrid(); // Clear grid on game over
            noTone(BUZZER_PIN);
            lcd.clear();
            break;
    }

    updateDisplay();
}

// === Active Note Management ===
void initActiveNotes() {
    activeNotesCount = 0;
}

// MODIFIED: Added currentSongTime to record spawn time
bool addActiveNoteFromData(int freq, int col, uint16_t durMs, unsigned long currentSongTime) {
    // Debug for the specific Champions note we're looking for
    
    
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
void runGame(unsigned long currentSongTime) { // Receives adjusted time

    spawnNotes(currentSongTime);

    checkHits(currentSongTime);
    checkMisses(currentSongTime);

    // Game over condition: All notes from the CURRENT song have been processed
    // (index is past the end) AND no notes are left on screen.
    static bool endOfSongReached = false;
    static unsigned long endOfSongTime = 0;
    
    // Check if we've reached the end of the song data
    if (currentProgmemNoteIndex >= currentSongNumNotes && !endOfSongReached) {
        endOfSongReached = true;
        endOfSongTime = currentSongTime;
        Serial.print(F("End of song data reached at time: ")); Serial.println(currentSongTime);
    }
    

    if (endOfSongReached && activeNotesCount == 0 && 
        (currentSongTime - endOfSongTime) > 2000) {
        // Reset for next game
        endOfSongReached = false;
        changeState(GAME_OVER);
        return;
    }
}


void spawnNotes(unsigned long currentSongTime) {

    // Safety counter to prevent infinite loops (should never be needed)
    uint8_t safetyCounter = 0;
    const uint8_t MAX_NOTES_PER_FRAME = 5; // Reasonable limit for notes to spawn in one frame
    
    while (nextNoteFreq > 0 && currentSongTime >= nextNoteAbsSpawnTime && safetyCounter < MAX_NOTES_PER_FRAME) {
        // CRITICAL: Actually spawn the note!
        addActiveNoteFromData(nextNoteFreq, nextNoteColumn, nextNoteDurationMs, currentSongTime);
        
        // Now read the next note for future spawning
        readNextNoteFromProgmem();
        
        // Increment safety counter
        safetyCounter++;
    }
    
    // If we hit the safety limit, log a warning
    if (safetyCounter >= MAX_NOTES_PER_FRAME) {
        Serial.println(F("WARN: Many notes spawned at once, consider increasing MAX_NOTES_PER_FRAME"));
    }
}


void checkHits(unsigned long currentSongTime) {
    for (int col = 0; col < NUM_COLS; col++) {
        if (digitalRead(buttonPins[col]) == LOW) { // Consider debouncing here if needed
            for (int i = activeNotesCount - 1; i >= 0; i--) {
                if (activeNotes[i].col == col) {
                    unsigned long elapsed = currentSongTime - activeNotes[i].spawnTime;
                    if (abs((long)elapsed - (long)FALL_DURATION) <= HIT_WINDOW_MS) {
                        playHitSound(activeNotes[i].freq);
                        combo++;
                        score += 10 * combo; // Or your scoring logic
                        removeActiveNoteAtIndex(i);
                        break; // Only hit one note per column per check cycle
                    }
                  
                }
            }

        }
    }
}


void checkMisses(unsigned long currentSongTime) {

    bool tempoIncreasing = (targetTempoMultiplier > tempoMultiplier + 0.05f);

    unsigned long currentMissLimit = FALL_DURATION + HIT_WINDOW_MS;
    if (tempoIncreasing) {
        currentMissLimit += TEMP_MISS_BUFFER; 
    }

    for (int i = activeNotesCount - 1; i >= 0; i--) {
        unsigned long elapsed = currentSongTime - activeNotes[i].spawnTime;

        if (elapsed > currentMissLimit) {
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


// === Buzzer Control ===
void playHitSound(int frequency) {
    tone(BUZZER_PIN, frequency, HIT_SOUND_DURATION_MS / tempoMultiplier);
}

void playMissSound(int frequency) {
   
    tone(BUZZER_PIN, frequency, MISS_SOUND_DURATION_MS / tempoMultiplier);
}


// === PROGMEM Song Reading ===
bool readNextNoteFromProgmem() {

    if (currentSongNotes == nullptr || currentProgmemNoteIndex >= currentSongNumNotes) {

        nextNoteFreq = 0;
        return false;
    }

    // Construct the address of the note within the current song's PROGMEM array
    const SongNote* notePtr = &currentSongNotes[currentProgmemNoteIndex];

    // Read data using the pointer
    nextNoteAbsSpawnTime = pgm_read_dword_near(&notePtr->startTimeMs);
    nextNoteFreq         = pgm_read_word_near(&notePtr->frequency);
    nextNoteDurationMs   = pgm_read_dword_near(&notePtr->durationMs);
    nextNoteColumn       = pgm_read_byte_near(&notePtr->column);
    
    
    // Increment index for next read
    currentProgmemNoteIndex++;
    
    // Debug output for the last few notes
    
    
    return true;
}
// === LED Grid Update ===
// MODIFIED: Calculate displayRow based on elapsed time
void updateLEDGrid(unsigned long currentSongTime) {
    uint16_t ledState = 0;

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



        if (bitIndex >= 0 && bitIndex < 16) { // Ensure valid index for 16 LEDs
            bitSet(ledState, bitIndex);
        } else {
             // This error shouldn't happen with the clamping above, but good to keep.
             Serial.print(F("  ERROR: Invalid bitIndex ")); Serial.println(bitIndex); // DEBUG
        }
    }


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

void setAllLEDs(uint16_t state) {
    digitalWrite(LATCH_PIN, LOW);
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, (state >> 8) & 0xFF); // High byte
    shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, state & 0xFF);        // Low byte
    digitalWrite(LATCH_PIN, HIGH);
}

// === Display Updates ===

void updateDisplay() {
    switch (currentState) {
        case PLAYING:   updateDisplayPlaying();   break;
        case PAUSED:    updateDisplayPaused();    break;
        case GAME_OVER: updateDisplayGameOver();  break;
        case OFF:       updateDisplayOff();       break;
        case MENU:      updateDisplayMenu();      break;
    }
}

void updateDisplayPlaying() {
    static int lastScore = -1;
    static int lastCombo = -1;
    static float lastTempo = -1.0f;
    char buffer[LCD_COLS + 1];

    if (score != lastScore || forceDisplayUpdate) {
        lcd.setCursor(0, 0);
        snprintf(buffer, sizeof(buffer), "Score: %-8d", score);
        lcd.print(buffer);
        lastScore = score;
    }
    if (combo != lastCombo || abs(tempoMultiplier - lastTempo) > 0.05f || forceDisplayUpdate) {
        lcd.setCursor(0, 1);
        // Format combo on left, tempo on right
        snprintf(buffer, sizeof(buffer), "Combo:%-3d T:%.1fx", combo, tempoMultiplier);
        // Pad remaining space
        for (int i = strlen(buffer); i < LCD_COLS; i++) buffer[i] = ' ';
        buffer[LCD_COLS] = '\0';
         lcd.print(buffer);
         lastCombo = combo;
         lastTempo = tempoMultiplier;
     }
     
     // Reset the flag after display is updated
     if (forceDisplayUpdate) {
         forceDisplayUpdate = false;
     }
 }

void updateDisplayPaused() {
    static float lastTempo = -1.0f;
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- PAUSED --    "));
    // Show current tempo on second line, update if changed
    if (abs(tempoMultiplier - lastTempo) > 0.05f || previousState == PLAYING) { // Update if tempo changed or just entered pause
        lcd.setCursor(0, 1);
        snprintf(buffer, sizeof(buffer), "Tempo: %.1fx      ", tempoMultiplier);
        buffer[LCD_COLS] = '\0'; // Ensure null termination after padding
        lcd.print(buffer);
        lastTempo = tempoMultiplier;
    }
}

void updateDisplayGameOver() {
    static int lastDisplayedScore = -1; // Track last displayed score to reduce flicker
    char buffer[LCD_COLS + 1];
    lcd.setCursor(0, 0);
    lcd.print(F("-- GAME OVER -- "));
    // Update score display only once upon entering game over or if score changes (unlikely)
    if (score != lastDisplayedScore || previousState == PLAYING) {
        lcd.setCursor(0, 1);
        snprintf(buffer, sizeof(buffer), "Final: %-8d", score);
    }
}

void updateDisplayOff() {
    lcd.setCursor(0, 0);
    lcd.print(F("  OFF  "));
    lcd.setCursor(0, 1);
    lcd.print(F("  Press to start  "));
}

void updateDisplayMenu() {
    static int lastDisplayedIndex = -1;
    char buffer[LCD_COLS + 1];

    if (selectedSongIndex < 0 || selectedSongIndex >= numSongs) {
         // Basic safety check if index somehow gets out of bounds
         selectedSongIndex = 0;
    }

    if (selectedSongIndex != lastDisplayedIndex || previousState != MENU) {
        lcd.setCursor(0, 0);
        lcd.print(F("SELECT SONG")); // Shorter Title maybe?
        // Clear rest of line 0
        for (int i = 11; i < LCD_COLS; i++) lcd.print(' ');


        // Get title from the allSongs array
        snprintf(buffer, sizeof(buffer), "> %s", allSongs[selectedSongIndex].title);
        // Pad with spaces
        for (int i = strlen(buffer); i < LCD_COLS; i++) {
            buffer[i] = ' ';
        }
        buffer[LCD_COLS] = '\0'; // Null-terminate

        lcd.setCursor(0, 1);
        lcd.print(buffer);

        lastDisplayedIndex = selectedSongIndex;
    }
}

// === Main Loop Logic ===
// === Metronome Logic === (Renamed for clarity, was at the bottom)
void updateMetronome(unsigned long currentSongTime) {
    // Only run if playing and servo is attached
    if (currentState != PLAYING || !metronomeServo.attached()) {
        return;
    }
    
    // Track tempo changes to handle them gracefully
    static float previousTempoMultiplier = 1.0f;
    
    // Calculate the time between beats based on the CURRENT song's original tempo and multiplier
    // Use currentOriginalMsPerBeat loaded in initializeNewGame()
    unsigned long currentMetronomeBeatInterval = (unsigned long)((float)currentOriginalMsPerBeat / tempoMultiplier);
    
    // Check if tempo has changed significantly (more than 10%)
    float tempoDifference = abs(previousTempoMultiplier - tempoMultiplier) / previousTempoMultiplier;
    if (tempoDifference > 0.1f) { // 10% change threshold
        // Tempo has changed significantly, reset the metronome timing
        // This prevents wild oscillations when changing tempo
        lastMetronomeSwingTime = currentSongTime - (currentMetronomeBeatInterval / 2);
        previousTempoMultiplier = tempoMultiplier;
        Serial.print(F("Tempo changed to: ")); Serial.println(tempoMultiplier);
    }
    
    // Check if enough time has passed for the next beat AND the interval is valid
    if (currentMetronomeBeatInterval > 0 && (currentSongTime - lastMetronomeSwingTime >= currentMetronomeBeatInterval)) {
        // Toggle target angle
        if (currentMetronomeAngle == METRONOME_LEFT_ANGLE) {
            currentMetronomeAngle = METRONOME_RIGHT_ANGLE;
        } else {
            currentMetronomeAngle = METRONOME_LEFT_ANGLE;
        }
        
        // Move the servo
        metronomeServo.write(currentMetronomeAngle);
        
        // Update the timing - add just one interval to maintain rhythm
        lastMetronomeSwingTime += currentMetronomeBeatInterval;
        
        // Improved catch-up logic: if we're more than one full beat behind,
        // reset to half a beat before current time (gives a smooth transition)
        if (currentSongTime - lastMetronomeSwingTime > currentMetronomeBeatInterval * 2) {
            lastMetronomeSwingTime = currentSongTime - (currentMetronomeBeatInterval / 2);
            Serial.println(F("Metronome resync")); // DEBUG
        }
    }
    

    previousTempoMultiplier = tempoMultiplier;
}
