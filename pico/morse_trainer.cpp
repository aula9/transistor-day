// ============================================================
//  Morse Trainer — Raspberry Pi Pico (RP2040)
//  Transistor + LED + active buzzer + SSD1306 OLED
// ------------------------------------------------------------
//  GP15 drives the 2N2222 base through a 1 kΩ resistor.
//  The transistor switches 5 V (VBUS) through the LED to ground.
//  A short pulse is a dot, three times longer is a dash.
//
//  The buzzer has its own pin, GP16, so the code can pulse it:
//  it only TICKS once at the start of each symbol and then goes
//  quiet, instead of droning on for the whole symbol.
//
//  The slide switch is read as an INPUT (GP17, internal pull-up):
//  closed = pin pulled to GND = muted, so the code simply skips
//  the tick while the LED keeps blinking.
//
//  Wiring:
//    GP15        -> 1 kΩ -> transistor base B
//    emitter E   -> GND.1
//    VBUS (5V)   -> 220 Ω -> LED anode; LED cathode -> collector C
//    GP16        -> buzzer (+);  buzzer (-) -> GND.3
//    GP17        -> slide switch 2 (common); switch 1 -> GND.4
//    OLED (I2C): GP4 = SDA, GP5 = SCL, VCC = 3V3, GND
//
//  Build with the Earle Philhower "arduino-pico" core (or the
//  official Mbed-based Pico core). This is C++ firmware for the
//  RP2040 — no Arduino board is involved. The buzzer must be an
//  ACTIVE type (internal oscillator); a passive buzzer will only
//  click because GP15 is driven with DC levels, not a square wave.
// ============================================================

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);

const int BASE = 15;
const int BUZZ = 16;        // buzzer, pulsed with a short tick
const int MUTE = 17;        // slide switch to GND: LOW = muted
const int T = 200;          // dot length in ms
const int BEEP = 60;        // length of one short tick from the buzzer

// ---------- Morse table: A-Z and 0-9 ----------
const char* morseFor(char c) {
  switch (c) {
    case 'A': return ".-";
    case 'B': return "-...";
    case 'C': return "-.-.";
    case 'D': return "-..";
    case 'E': return ".";
    case 'F': return "..-.";
    case 'G': return "--.";
    case 'H': return "....";
    case 'I': return "..";
    case 'J': return ".---";
    case 'K': return "-.-";
    case 'L': return ".-..";
    case 'M': return "--";
    case 'N': return "-.";
    case 'O': return "---";
    case 'P': return ".--.";
    case 'Q': return "--.-";
    case 'R': return ".-.";
    case 'S': return "...";
    case 'T': return "-";
    case 'U': return "..-";
    case 'V': return "...-";
    case 'W': return ".--";
    case 'X': return "-..-";
    case 'Y': return "-.--";
    case 'Z': return "--..";
    case '0': return "-----";
    case '1': return ".----";
    case '2': return "..---";
    case '3': return "...--";
    case '4': return "....-";
    case '5': return ".....";
    case '6': return "-....";
    case '7': return "--...";
    case '8': return "---..";
    case '9': return "----.";
  }
  return "";
}

// ---------- OLED drawing ----------
// word      : the whole word being sent
// letterIdx : index of the letter being sent now
// code      : Morse code of that letter ("" when idle)
// symIdx    : index of the dot/dash being sent now (-1 = none)
void drawScreen(const String& word, int letterIdx, const char* code, int symIdx) {
  display.clearDisplay();

  // --- word row (textSize 2, 12 px per character) ---
  const int MAXCHARS = 10;
  int start = 0;
  if (letterIdx >= MAXCHARS) start = letterIdx - MAXCHARS + 1;   // scroll window
  display.setTextSize(2);
  for (int i = start; i < (int)word.length() && i < start + MAXCHARS; i++) {
    int x = (i - start) * 12 + 1;
    bool cur = (i == letterIdx && letterIdx >= 0);
    if (cur) display.fillRect(x - 1, 2, 13, 18, SSD1306_WHITE);
    display.setTextColor(cur ? SSD1306_BLACK : SSD1306_WHITE);
    display.setCursor(x, 4);
    display.print(word[i]);
  }

  // --- dot/dash row (drawn as real symbols, centred) ---
  // Dot width 10, dash width 20, gap 5.
  // Worst case "-----" = 5*20 + 4*5 = 120 px -> fits in 128.
  if (code && code[0]) {
    int n = strlen(code);
    int total = 0;
    for (int i = 0; i < n; i++) total += (code[i] == '.' ? 10 : 20);
    total += 5 * (n - 1);
    int x = (128 - total) / 2;
    int cy = 38;

    for (int i = 0; i < n; i++) {
      int w = (code[i] == '.' ? 10 : 20);
      bool cur = (i == symIdx);
      uint16_t col = cur ? SSD1306_BLACK : SSD1306_WHITE;
      if (cur) display.fillRect(x - 4, cy - 11, w + 8, 22, SSD1306_WHITE);
      if (code[i] == '.') {
        display.fillCircle(x + w / 2, cy, 4, col);
      } else {
        display.fillRect(x, cy - 4, w, 8, col);
      }
      x += w + 5;
    }
  }

  // --- bottom status line ---
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 56);
  if (code && code[0] && letterIdx >= 0) {
    display.print("letter ");
    display.print(word[letterIdx]);
    display.print("  ");
    display.print(letterIdx + 1);
    display.print("/");
    display.print(word.length());
  } else {
    display.print("Type a word A-Z 0-9");
  }

  display.display();
}

// ---------- Morse sender ----------
void sendMorse(const String& word) {
  for (int i = 0; i < (int)word.length(); i++) {
    const char* code = morseFor(word[i]);
    if (!code || !code[0]) continue;
    int n = strlen(code);

    // show the letter first, with no symbol highlighted yet
    drawScreen(word, i, code, -1);
    delay(T);

    for (int s = 0; s < n; s++) {
      drawScreen(word, i, code, s);          // highlight the symbol we send now

      int dur = (code[s] == '.' ? T : 3 * T); // dot = T, dash = 3T
      int tick = min(BEEP, dur);              // never longer than the symbol

      digitalWrite(BASE, HIGH);              // LED: lit for the whole symbol
      if (digitalRead(MUTE) == HIGH) {        // switch open = sound on
        tone(BUZZ, 2200);                    // a short high "tick"
        delay(tick);
        noTone(BUZZ);                        // then silence for the rest
        delay(dur - tick);                   // rest of the symbol, LED only
      } else {
        delay(dur);                          // muted: LED only, no sound
      }

      digitalWrite(BASE, LOW);
      if (s < n - 1) delay(T);               // gap between symbols
    }

    // gap between letters: 2T here + T before the next letter's first
    // symbol = 3T total (standard Morse inter-letter gap)
    drawScreen(word, i, code, -1);
    delay(2 * T);
  }
  drawScreen(word, -1, "", -1);
}

// keep only digits and uppercase letters
String sanitize(const String& in) {
  String out = "";
  for (int i = 0; i < (int)in.length(); i++) {
    char c = in[i];
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out += c;
  }
  return out;
}

void setup() {
  pinMode(BASE, OUTPUT);
  digitalWrite(BASE, LOW);
  pinMode(BUZZ, OUTPUT);          // buzzer pin: pulsed, not left on
  digitalWrite(BUZZ, LOW);
  pinMode(MUTE, INPUT_PULLUP);    // slide switch to GND: LOW = muted
  Serial.begin(115200);

  // explicit I2C pins for the Pico (GP4 = SDA, GP5 = SCL)
  Wire.setSDA(4);
  Wire.setSCL(5);
  Wire.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found — check wiring on GP4/GP5 and 0x3C address.");
    // keep going so the LED/buzzer still work even without the display
  }
  display.clearDisplay();
  display.display();

  Serial.println("Morse Trainer ready (Raspberry Pi Pico).");
  Serial.println("Startup message: 1947");

  // send the birth year once, then wait for input
  sendMorse("1947");

  Serial.println("Type a word (A-Z, 0-9) and press Enter:");
}

void loop() {
  static String buf = "";

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (buf.length() == 0) continue;
      String word = sanitize(buf);
      buf = "";
      if (word.length() == 0) {
        Serial.println("Nothing to send (use A-Z, 0-9).");
      } else {
        Serial.print("Sending: ");
        Serial.println(word);
        sendMorse(word);
        Serial.println("Done. Send another word:");
      }
      return;
    } else if (buf.length() < 40) {
      buf += c;
    }
  }
}
