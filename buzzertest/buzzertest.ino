#define BUZZER_PIN 8

void setup() {
  pinMode(BUZZER_PIN, OUTPUT);
}

void loop() {
  tone(BUZZER_PIN, 440); // A4 note
  delay(500);
  noTone(BUZZER_PIN);
  delay(500);
}
