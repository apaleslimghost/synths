#include <Adafruit_NeoPixel.h>
#include <Trill.h>
#include <MIDIUSB.h>
#include <PitchToNote.h>

const unsigned int NUM_TOTAL_PADS = 30;
CustomSlider::WORD rawData[NUM_TOTAL_PADS];

Adafruit_NeoPixel leftPixels(3, A3);
Adafruit_NeoPixel rightPixels(9, D5);
Trill touchSensor;
uint8_t sliderPads[4] = { 18, 17, 20, 19 };
CustomSlider slider;

uint8_t keyPads[24] = { 14, 0, 13, 29, 12, 28, 11, 10, 27, 9, 26, 8, 7, 25, 6, 24, 5, 23, 4, 3, 22, 2, 21, 1 };

const byte notePitches[24] = {pitchF3, pitchG3b, pitchG3, pitchA3b, pitchA3, pitchB3b, pitchB3, pitchC4, pitchD4b, pitchD4, pitchE4b, pitchE4, pitchF4, pitchG4b, pitchG4, pitchA4b, pitchA4, pitchB4b, pitchB4, pitchC5, pitchD5b, pitchD5, pitchE5b, pitchE5};

uint8_t buttonPads[2] = { 16, 15 };
bool pressedButtons[2];
bool previousButtons[2];
unsigned long lastPressed;

int octave = 0;

bool pressedPads[128];
bool previousPads[128];

float MIN_TOUCH_VALUE = 100.0; 
float MAX_TOUCH_VALUE = 2500.0;

uint32_t octaveColours[4] = {
  Adafruit_NeoPixel::Color(0, 0, 0),
  Adafruit_NeoPixel::Color(0, 0, 0xff),
  Adafruit_NeoPixel::Color(0x33, 0, 0xff),
  Adafruit_NeoPixel::Color(0xff, 0x33, 0xff)
};

void setup() {
  pinMode(D3, OUTPUT);
  pinMode(D2, OUTPUT);

  leftPixels.begin();
  leftPixels.clear();
  leftPixels.fill(leftPixels.Color(0xFF, 0x00, 0xFF));
  leftPixels.show();

  rightPixels.begin();
  rightPixels.clear();
  rightPixels.fill(leftPixels.Color(0xFF, 0x00, 0xFF));
  rightPixels.show();

  while (int code = touchSensor.begin(Trill::TRILL_CRAFT, 0x30, &Wire1)) {
    Serial.printf("error %d initialising trill craft, retrying\n", code);
    delay(100);
  }

  slider.setup(sliderPads, 4);

  touchSensor.setMode(Trill::DIFF);
  touchSensor.setScanSettings(0, 16);
  touchSensor.setPrescaler(4);

  updateLogoLeds();
  writeSliderLeds(-1);
}

void writeOctaveLeds() {
  rightPixels.setPixelColor(0, octaveColours[constrain(-octave, 0, 3)]);
  rightPixels.setPixelColor(1, octaveColours[constrain(octave, 0, 3)]);
  rightPixels.show();
}

void writeSliderLeds(int position) {
  if (position == -1) {
    rightPixels.setPixelColor(5, rightPixels.Color(0x33, 0X33, 0xff));
    rightPixels.show();
    return;
  }

  float ledPosition = (6.0 * static_cast<float>(position)) / 384.0;
  int led = floor(ledPosition);
  float amountR = ledPosition - led;
  float amountL = 1.0 - amountR;

  rightPixels.setPixelColor(
    led + 2,
    rightPixels.Color(0x33 * amountL, 0X33 * amountL, 0xff * amountL));
  rightPixels.setPixelColor(
    led + 3,
    rightPixels.Color(0x33 * amountR, 0X33 * amountR, 0xff * amountR));
  rightPixels.show();
}

uint32_t logoLedColor(float pos) {
  int r = 0xdf * (abs(pos - 0.5));
  int g = 0;
  int b = 0xa7;

  return Adafruit_NeoPixel::Color(r, g, b);
}

void updateLogoLeds() {
  int time = millis();
  int a = time % 13000;
  int b = (time + 1750) % 7000;
  int c = (time + 3500) % 5000;
  float aPos = static_cast<float>(a) / 13000.0;
  float bPos = static_cast<float>(b) / 7000.0;
  float cPos = static_cast<float>(c) / 5000.0;

  leftPixels.setPixelColor(0, logoLedColor(aPos));
  leftPixels.setPixelColor(1, logoLedColor(bPos));
  leftPixels.setPixelColor(2, logoLedColor(cPos));
  leftPixels.show();
}

void noteOn(byte channel, byte pitch, byte velocity) {
  midiEventPacket_t noteOn = {0x09, 0x90 | channel, pitch, velocity};

  MidiUSB.sendMIDI(noteOn);
}

void noteOff(byte channel, byte pitch, byte velocity) {
  midiEventPacket_t noteOff = {0x08, 0x80 | channel, pitch, velocity};

  MidiUSB.sendMIDI(noteOff);
}

void afterTouch(byte channel, byte pitch, byte velocity) {
  midiEventPacket_t afterTouch = {0x0A, 0xA0 | channel, pitch, velocity};

  MidiUSB.sendMIDI(afterTouch);
}

void pitchBend(byte channel, int value) {
  // value range: 0–16383, with 8192 as center
  byte lsb = value & 0x7F;
  byte msb = (value >> 7) & 0x7F;

  midiEventPacket_t pitchBend = {0x0E, 0xE0 | channel, lsb, msb};

  MidiUSB.sendMIDI(pitchBend);
}

void loop() {
  delay(50);
  updateLogoLeds();

  if (!touchSensor.requestRawData()) {
    Serial.println("couldn't read from trill");
    return setup();
  }

  unsigned n = 0;
  // read all the data from the device into a local buffer
  while (touchSensor.rawDataAvailable() > 0 && n < NUM_TOTAL_PADS) {
    rawData[n++] = touchSensor.rawDataRead();
  }

  for(int i = 0; i < 24; i++) {
    int data = rawData[keyPads[i]];
    byte velocity = map(constrain(data, MIN_TOUCH_VALUE, MAX_TOUCH_VALUE), MIN_TOUCH_VALUE, MAX_TOUCH_VALUE, 0, 127);
    byte pitch = notePitches[i] + 12 * octave;
  
    if (data > MIN_TOUCH_VALUE) {
      pressedPads[pitch] = 1;
    } else {
      pressedPads[pitch] = 0;
    }


    if (pressedPads[pitch] != previousPads[pitch]) {
      if (pressedPads[pitch]) {
        noteOn(0, pitch, velocity);
        digitalWrite(D2, HIGH);
      } else {
        noteOff(0, pitch, 0);
        digitalWrite(D2, LOW);
        analogWrite(0, 0);
      }
    }

    previousPads[pitch] = pressedPads[pitch];

    if(pressedPads[pitch]) {
      analogWrite(D3, map(constrain(data, MIN_TOUCH_VALUE, MAX_TOUCH_VALUE), MIN_TOUCH_VALUE, MAX_TOUCH_VALUE, 0, 255));
      afterTouch(0, pitch, velocity);
    }
  }

  for(int i = 0; i < 2; i++) {
    int data = rawData[buttonPads[i]];
    if(data > MIN_TOUCH_VALUE) {
      pressedButtons[i] = 1;
    } else {
      pressedButtons[i] = 0;
    }

    if (pressedButtons[i] != previousButtons[i] && millis() - lastPressed > 100) {
      lastPressed = millis();
      if (pressedButtons[i])  {
        for(int i = 0; i < 24; i++) {
          byte pitch = notePitches[i] + 12 * octave;
            
          if (pressedPads[pitch]) {
            noteOff(0, pitch, 0);
            digitalWrite(D2, LOW);
          }
        }

        octave = constrain(octave + (i ? 1 : -1), -3, 3);
      }
    }

    previousPads[i] = pressedButtons[i];
  }

  slider.process(rawData);

  int sliderPosition = slider.touchLocation(0);

  if(sliderPosition == -1) {
    pitchBend(0, 8192);
  } else {
    pitchBend(0, map(sliderPosition, 0, 384, 0, 16383));
  }

  rightPixels.clear();
  writeOctaveLeds();
  writeSliderLeds(sliderPosition);

  MidiUSB.flush();
}
