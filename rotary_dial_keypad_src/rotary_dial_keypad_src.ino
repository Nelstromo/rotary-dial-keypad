// Rotary Dial Keypad - Pico W (Arduino-Pico)
// Dial: PULSE lead -> GP5 (pin 7), GND lead -> GND (pin 8)

#include <pico/time.h>
#include <hardware/gpio.h>
#include <KeyboardBLE.h>
#include <PicoBluetoothBLEHID.h>

constexpr uint8_t DIAL_PIN = 5;
constexpr bool DIAL_IDLE_HIGH = false;  // false = closed at rest (LOW), true = open at rest (HIGH)
constexpr bool DIAL_DEBUG = false;       // print each pulse

class RotaryDial {
public:
  RotaryDial(uint8_t pin, bool idleHigh) : pin_(pin), idleHigh_(idleHigh) {}

  void start() {
    stop();
    pinMode(pin_, INPUT_PULLUP);
    delayMicroseconds(200);
    begin(gpio_get(pin_), millis());
    running_ = add_repeating_timer_ms(-(int32_t)SAMPLE_MS, onTimer, this, &timer_);
  }

  void stop() {
    if (running_) {
      cancel_repeating_timer(&timer_);
      running_ = false;
    }
  }

  // Next dialed digit (0-9), or -1 if none
  int read() {
    if (read_ == write_) return -1;
    const int digit = queue_[read_];
    read_ = (read_ + 1) % QUEUE_SLOTS;
    return digit;
  }

  bool available() const { return read_ != write_; }
  uint8_t pulsesInProgress() const { return pulses_; }
  uint32_t rejectedDigits() const { return rejected_; }

  void begin(bool level, uint32_t nowMs) {
    rawLevel_ = level;
    rawSinceMs_ = nowMs;
    stableLevel_ = level;
    lastEdgeMs_ = nowMs;
    pulses_ = 0;
    read_ = 0;
    write_ = 0;
  }

  void update(bool level, uint32_t nowMs) {
    if (level != rawLevel_) {
      rawLevel_ = level;
      rawSinceMs_ = nowMs;
    }

    if (rawLevel_ != stableLevel_ && (uint32_t)(nowMs - rawSinceMs_) >= DEBOUNCE_MS) {
      stableLevel_ = rawLevel_;
      lastEdgeMs_ = rawSinceMs_;
      if (stableLevel_ != idleHigh_ && pulses_ < 255) {
        pulses_ = pulses_ + 1;
      }
    }

    if (stableLevel_ == idleHigh_ && pulses_ > 0 &&
        (uint32_t)(nowMs - lastEdgeMs_) >= DIGIT_GAP_MS) {
      finishDigit();
    }
  }

  static constexpr uint16_t DEBOUNCE_MS = 8;
  static constexpr uint16_t DIGIT_GAP_MS = 300; //Possible issue-------------------------
  static constexpr uint8_t SAMPLE_MS = 2;

private:
  static constexpr uint8_t QUEUE_SLOTS = 9;

  static bool onTimer(repeating_timer_t* timer) {
    RotaryDial* self = static_cast<RotaryDial*>(timer->user_data);
    self->update(gpio_get(self->pin_), millis());
    return true;
  }

  void finishDigit() {
    const uint8_t pulses = pulses_;
    pulses_ = 0;
    if (pulses > 10) {
      rejected_ = rejected_ + 1;
      return;
    }
    const uint8_t next = (write_ + 1) % QUEUE_SLOTS;
    if (next != read_) {
      queue_[write_] = pulses % 10;  // 10 pulses = 0
      write_ = next;
    }
  }

  uint8_t pin_;
  bool idleHigh_;

  bool rawLevel_ = false;
  uint32_t rawSinceMs_ = 0;
  bool stableLevel_ = false;
  uint32_t lastEdgeMs_ = 0;
  volatile uint8_t pulses_ = 0;
  volatile uint32_t rejected_ = 0;

  volatile uint8_t queue_[QUEUE_SLOTS] = {};
  volatile uint8_t read_ = 0;
  volatile uint8_t write_ = 0;

  repeating_timer_t timer_ = {};
  bool running_ = false;
};

RotaryDial dial(DIAL_PIN, DIAL_IDLE_HIGH);

// --------------------Shift switch and alternate keys-----------------------
constexpr int SHIFT_SWITCH_PIN = 2;
constexpr uint16_t SHIFT_DEBOUNCE_MS = 20;

bool shiftEnabled = false;
bool shiftRawEnabled = false;
uint32_t shiftRawSinceMs = 0;

// Indexed by digit: 0 = Enter; 1-5 = +, -, /, *, =; 6-9 are unused.
constexpr uint8_t SHIFT_KEYS[] = {KEY_RETURN, '+', '-', '/', '*', '=', 0, 0, 0, 0};

void beginShiftSwitch() {
  if (SHIFT_SWITCH_PIN < 0) return;

  // The switch supplies HIGH when ON; the pull-down holds it LOW when OFF.
  pinMode(SHIFT_SWITCH_PIN, INPUT_PULLDOWN);
  shiftRawEnabled = digitalRead(SHIFT_SWITCH_PIN) == HIGH;
  shiftRawSinceMs = millis();
}

void updateShiftSwitch() {
  if (SHIFT_SWITCH_PIN < 0) return;

  const bool rawEnabled = digitalRead(SHIFT_SWITCH_PIN) == HIGH;
  const uint32_t nowMs = millis();
  if (rawEnabled != shiftRawEnabled) {
    shiftRawEnabled = rawEnabled;
    shiftRawSinceMs = nowMs;
  }

  if ((uint32_t)(nowMs - shiftRawSinceMs) >= SHIFT_DEBOUNCE_MS) {
    shiftEnabled = shiftRawEnabled;
  }
}

// --------------------7-segment display-------------------------------------
// Segments A-G use GP6-GP12 through 470 ohm resistors; DP uses GP13.
// DP13 shouldn't be used.
constexpr uint8_t DISPLAY_SEGMENT_PINS[] = {7, 6, 11, 12, 13, 8, 9};
constexpr uint8_t DISPLAY_DP_PIN = 13;

// Bits 0-6 correspond to segments A-G. HIGH turns a segment on.
constexpr uint8_t DISPLAY_DIGITS[] = {
  //All of the possible segment comninations
  0b00111111,  // 0: A B C D E F
  0b00000110,  // 1:   B C
  0b01011011,  // 2: A B   D E   G
  0b01001111,  // 3: A B C D     G
  0b01100110,  // 4:   B C     F G
  0b01101101,  // 5: A   C D   F G
  0b01111101,  // 6: A   C D E F G
  0b00000111,  // 7: A B C
  0b01111111,  // 8: A B C D E F G
  0b01101111,  // 9: A B C D   F G
};

void beginDisplay() {
  // Start blank and keep the decimal point off.
  for (const uint8_t pin : DISPLAY_SEGMENT_PINS) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
  digitalWrite(DISPLAY_DP_PIN, LOW);
  pinMode(DISPLAY_DP_PIN, OUTPUT);
}

void showDigit(uint8_t digit) {
  if (digit > 9) return;

  const uint8_t segments = DISPLAY_DIGITS[digit];
  // Loop through and add each segment needed to display the correct digit
  for (uint8_t segment = 0; segment < 7; ++segment) {
    digitalWrite(DISPLAY_SEGMENT_PINS[segment],
                 (segments & (1u << segment)) ? HIGH : LOW);
  }
}

//-----------------------------Individual LEDs--------------------------------
// LED1-LED10: GP14-GP21, GP26, GP27. HIGH turns an LED on.
// Indexed by digit: 0 uses LED10; 1-9 use LED1-LED9.
constexpr uint8_t INDICATOR_LED_PINS[] = {27, 15, 14, 16, 17, 18, 19, 20, 21, 26};

void beginIndicatorLeds() {
  for (const uint8_t pin : INDICATOR_LED_PINS) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
}

void selectIndicatorLed(uint8_t digit) {
  if (digit > 9) return;

  // Turn off the previous LED before lighting the selected one.
  for (const uint8_t pin : INDICATOR_LED_PINS) {
    digitalWrite(pin, LOW);
  }

  //Turn on the correct LED
  digitalWrite(INDICATOR_LED_PINS[digit], HIGH);
}

void setup() {
  beginDisplay();
  beginIndicatorLeds();
  beginShiftSwitch();
  KeyboardBLE.begin("Rotary Dial");
  Serial.begin(115200);
  const uint32_t startMs = millis();
  while (!Serial && (millis() - startMs) < 2000) {
    delay(10);
  }

  dial.start();

}

void loop() {

  if (DIAL_DEBUG) {
    static uint8_t lastPulses = 0;
    const uint8_t pulses = dial.pulsesInProgress();
    if (pulses != lastPulses) {
      if (pulses > 0) {
        Serial.print("  pulse ");
        Serial.println(pulses);
      }
      lastPulses = pulses;
    }
  }

  const int digit = dial.read();
  if (digit >= 0) {
    updateShiftSwitch();
    Serial.print("Dialed: ");
    Serial.println(digit);
    showDigit(digit);
    selectIndicatorLed(digit);
    // Send a digit normally, or the alternate key when Shift is ON.
    const uint8_t key = shiftEnabled ? SHIFT_KEYS[digit]
                                    : static_cast<uint8_t>('0' + digit);
    if (key != 0) {
      KeyboardBLE.write(key);
    }
  }
}
