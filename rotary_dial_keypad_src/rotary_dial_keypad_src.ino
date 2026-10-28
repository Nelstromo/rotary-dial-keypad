// Rotary Dial Keypad - Pico W (Arduino-Pico)
// Dial: PULSE lead -> GP5 (pin 7), GND lead -> GND (pin 8)

#include <pico/time.h>
#include <hardware/gpio.h>

constexpr uint8_t DIAL_PIN = 5;
constexpr bool DIAL_IDLE_HIGH = false;  // false = closed at rest (LOW), true = open at rest (HIGH)
constexpr bool DIAL_DEBUG = true;       // print each pulse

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

  static constexpr uint16_t DEBOUNCE_MS = 10;
  static constexpr uint16_t DIGIT_GAP_MS = 150;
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

void setup() {
  Serial.begin(115200);
  const uint32_t startMs = millis();
  while (!Serial && (millis() - startMs) < 2000) {
    delay(10);
  }

  dial.start();

  // >>> Teammates: set up the display, LEDs, Shift switch and Bluetooth here.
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
    Serial.print("Dialed: ");
    Serial.println(digit);

    // >>> Teammates: show the digit and send it as a key press here.
  }

  // >>> Teammates: the rest of the main loop goes here.
}
