#include <Arduino.h>
#include <Wire.h>
#include "DFRobotDFPlayerMini.h"

// address for I²C
#define SLAVE_ADDR 0x42

// Init DFPlayer Mini
HardwareSerial dfSerial(1);
DFRobotDFPlayerMini dfPlayer;

// RX TX Pins
const int QT_PY_RX_PIN = A0; // DFPlayer TX -> QT Py RX
const int QT_PY_TX_PIN = A1; // QT Py TX -> (1k ohm resistor) -> DFPlayer RX


volatile int requestedTrack = 0;
volatile bool newTrackRequested = false;

// on recieve I²C
void onReceive(int numBytes) {
  while (Wire.available()) {
    int val = Wire.read();
    if (val > 0) {
      requestedTrack = val;
      newTrackRequested = true;
    }
  }
}

 // Placeholder response if master reads
void onRequest() {
  Wire.write(0);
}

// init I²C and DFPlayer
void setup() {
  dfSerial.begin(9600, SERIAL_8N1, QT_PY_RX_PIN, QT_PY_TX_PIN);
  delay(500);

  if (!dfPlayer.begin(dfSerial, false)) {
  } else {
    delay(500);
    dfPlayer.volume(30);
    delay(500);

  }
  Wire.begin((uint8_t)SLAVE_ADDR);
  Wire.onReceive(onReceive);
  Wire.onRequest(onRequest);

}

// If new sound requested, play it 
void loop() {
  if (newTrackRequested) {
    noInterrupts();
    int track = requestedTrack;
    newTrackRequested = false;
    Serial.println(track);
    interrupts();

    dfPlayer.play(track); // Plays /00XX.mp3
  }

  delay(10);
}