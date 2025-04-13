#include <SPI.h>
#include <SD.h>

// --- Configuration ---
#define BUZZER_PIN 8   // Digital pin for the passive buzzer
#define SD_CS_PIN 10   // Chip Select pin for the SD card module (usually 10 or 4)
#define NOTE_GAP_MS 30 // Small delay (milliseconds) between notes (optional)

File songFile; // Global variable to hold the file object

void setup() {
  Serial.begin(9600);
  while (!Serial); // Wait for Serial monitor to open

  Serial.println("Initializing SD card...");

  // Initialize the SD card
  // Note: If pin 10 is not used for CS, it must be kept as an output
  // otherwise SD library functions may not work.
  pinMode(10, OUTPUT); // Set default CS pin to output even if not used for SD

  if (!SD.begin(SD_CS_PIN)) {
    Serial.println("SD Card Initialization failed!");
    Serial.println("Check connections, card formatting, or CS pin.");
    while (true); // Halt execution
  }
  Serial.println("SD card initialized.");

  // Set the buzzer pin as an output
  pinMode(BUZZER_PIN, OUTPUT);

  Serial.println("\nReady to play songs from SD Card.");
  Serial.println("Enter the filename (e.g., BASKET.CSV) in the Serial Monitor:");
}

void loop() {
  // Check if user has entered data in the Serial Monitor
  if (Serial.available() > 0) {
    // Read the incoming filename string until newline
    String filename = Serial.readStringUntil('\n');
    filename.trim(); // Remove any leading/trailing whitespace or newline chars

    if (filename.length() > 0) {
      Serial.print("Attempting to play: ");
      Serial.println(filename);
      playSong(filename.c_str()); // Pass filename as a C-style string
    }
  }

  // Nothing else happens in the main loop - waits for Serial input
}

// Function to play a song from a CSV file on the SD card
void playSong(const char* filename) {
  // Open the file on the SD card
  songFile = SD.open(filename);

  if (!songFile) {
    Serial.print("Error opening ");
    Serial.println(filename);
    return; // Exit the function if file couldn't be opened
  }

  Serial.print("Playing ");
  Serial.print(filename);
  Serial.println("...");

  // Optional: Read and discard the header line
  if (songFile.available()) {
    songFile.readStringUntil('\n'); // Reads "frequency,duration,column" and ignores it
  }

  // Read the file line by line
  while (songFile.available()) {
    String line = songFile.readStringUntil('\n');
    line.trim(); // Remove potential whitespace/CRLF issues

    if (line.length() == 0) continue; // Skip empty lines

    // --- Parse the CSV line ---
    // Find the first comma (separates frequency and duration)
    int firstComma = line.indexOf(',');
    if (firstComma == -1) {
      Serial.print("Warning: Malformed line (no comma): ");
      Serial.println(line);
      continue; // Skip this line
    }

    // Find the second comma (separates duration and column) - optional
    // We don't need the column data for this simple player
    // int secondComma = line.indexOf(',', firstComma + 1);
    // if (secondComma == -1) {
    //   Serial.print("Warning: Malformed line (only one comma?): ");
    //   Serial.println(line);
    //   continue; // Or assume format is just freq,duration
    // }

    // Extract frequency string
    String freqStr = line.substring(0, firstComma);
    // Extract duration string
    String durStr = line.substring(firstComma + 1); // Go to end, or to secondComma if needed
    // String durStr = line.substring(firstComma + 1, secondComma); // If using column data later

    // Convert strings to numbers
    float freq = freqStr.toFloat();
    float durationSec = durStr.toFloat();

    // --- Play the Note ---
    // Convert duration from seconds (float) to milliseconds (long)
    long durationMs = max(1L, (long)(durationSec * 1000.0));

    // Play the tone if frequency is > 0
    if (freq > 0) {
      tone(BUZZER_PIN, (unsigned int)freq, durationMs);
      // Delay for the note duration PLUS the gap
      delay(durationMs + NOTE_GAP_MS);
      // noTone(BUZZER_PIN); // Often redundant but can ensure silence
    } else {
      // If frequency is 0 or invalid, treat as a rest
      delay(durationMs + NOTE_GAP_MS);
    }

     // Small safety delay
     if(durationMs + NOTE_GAP_MS <= 0) {
         delay(1);
     }
  }

  // Close the file when finished reading
  songFile.close();
  Serial.println("Playback finished.");
  Serial.println("\nEnter another filename:");
}