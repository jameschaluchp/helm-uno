// Helm Uno R3 USB-UART differential-drive motor controller with 350 ms watchdog.
// Safe for bench testing with no motor driver attached; echoes live PWM & direction.

const uint8_t PIN_L_RPWM = 5;
const uint8_t PIN_L_LPWM = 6;
const uint8_t PIN_L_EN   = 7;
const uint8_t PIN_R_EN   = 8;
const uint8_t PIN_R_RPWM = 9;
const uint8_t PIN_R_LPWM = 10;
const uint8_t PIN_ESTOP  = 12; // Active-low E-Stop input (open = normal)

const unsigned long WATCHDOG_MS = 350;
const size_t LINE_BUF_LEN = 48;

char lineBuf[LINE_BUF_LEN];
size_t linePos = 0;

int16_t curLeft = 0;
int16_t curRight = 0;
unsigned long lastCmdMs = 0;
bool watchdogTripped = true;

char dirChar(int16_t pwm) {
  if (pwm > 0) return 'F';
  if (pwm < 0) return 'R';
  return 'S';
}

bool estopActive() {
  return digitalRead(PIN_ESTOP) == LOW;
}

void writeChannel(uint8_t pinFwd, uint8_t pinRev, uint8_t pinEn, int16_t pwm) {
  int16_t clamped = constrain(pwm, -255, 255);
  if (clamped > 0) {
    digitalWrite(pinEn, HIGH);
    analogWrite(pinRev, 0);
    analogWrite(pinFwd, (uint8_t)clamped);
  } else if (clamped < 0) {
    digitalWrite(pinEn, HIGH);
    analogWrite(pinFwd, 0);
    analogWrite(pinRev, (uint8_t)(-clamped));
  } else {
    analogWrite(pinFwd, 0);
    analogWrite(pinRev, 0);
    digitalWrite(pinEn, LOW);
  }
}

void applyMotors(int16_t leftPwm, int16_t rightPwm) {
  if (estopActive()) {
    leftPwm = 0;
    rightPwm = 0;
  }
  curLeft = constrain(leftPwm, -255, 255);
  curRight = constrain(rightPwm, -255, 255);
  writeChannel(PIN_L_RPWM, PIN_L_LPWM, PIN_L_EN, curLeft);
  writeChannel(PIN_R_RPWM, PIN_R_LPWM, PIN_R_EN, curRight);
  digitalWrite(LED_BUILTIN, (curLeft != 0 || curRight != 0) ? HIGH : LOW);
}

void sendStatus() {
  Serial.print(F("OK "));
  Serial.print(curLeft);
  Serial.print(' ');
  Serial.print(curRight);
  Serial.print(' ');
  Serial.print(dirChar(curLeft));
  Serial.print(' ');
  Serial.print(dirChar(curRight));
  Serial.print(' ');
  Serial.println(estopActive() ? 1 : 0);
}

uint8_t xorChecksum(const char *s, size_t len) {
  uint8_t x = 0;
  for (size_t i = 0; i < len; ++i) {
    x ^= (uint8_t)s[i];
  }
  return x;
}

void handleLine(char *line) {
  if (line[0] == '\0') return;

  if (line[0] == 'S' && line[1] == '\0') {
    applyMotors(0, 0);
    lastCmdMs = millis();
    watchdogTripped = false;
    sendStatus();
    return;
  }

  if (line[0] == 'P' && line[1] == '\0') {
    sendStatus();
    return;
  }

  if (line[0] == 'V' && line[1] == '\0') {
    Serial.println(F("INFO helm-uno 1.0 diff_drive watchdog_ms=350"));
    return;
  }

  if (line[0] == 'M' && line[1] == ' ') {
    // Format: M <left_pwm> <right_pwm> <2-hex-xor-of-prefix-before-last-space>
    char *lastSpace = strrchr(line, ' ');
    if (!lastSpace || lastSpace <= line + 2) {
      Serial.println(F("ERR FMT"));
      return;
    }
    uint8_t expected = xorChecksum(line, (size_t)(lastSpace - line));
    unsigned long provided = strtoul(lastSpace + 1, nullptr, 16);
    if ((uint8_t)provided != expected) {
      Serial.println(F("ERR CRC"));
      return;
    }

    int leftVal = 0;
    int rightVal = 0;
    *lastSpace = '\0';
    if (sscanf(line + 2, "%d %d", &leftVal, &rightVal) != 2) {
      Serial.println(F("ERR PARSE"));
      return;
    }
    applyMotors((int16_t)leftVal, (int16_t)rightVal);
    lastCmdMs = millis();
    watchdogTripped = false;
    sendStatus();
    return;
  }

  Serial.println(F("ERR CMD"));
}

void setup() {
  pinMode(PIN_L_RPWM, OUTPUT);
  pinMode(PIN_L_LPWM, OUTPUT);
  pinMode(PIN_L_EN, OUTPUT);
  pinMode(PIN_R_RPWM, OUTPUT);
  pinMode(PIN_R_LPWM, OUTPUT);
  pinMode(PIN_R_EN, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(PIN_ESTOP, INPUT_PULLUP);

  applyMotors(0, 0);
  Serial.begin(115200);
  lastCmdMs = millis();
  Serial.println(F("HELM_UNO_READY"));
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuf[linePos] = '\0';
      handleLine(lineBuf);
      linePos = 0;
    } else if (linePos + 1 < LINE_BUF_LEN) {
      lineBuf[linePos++] = c;
    } else {
      linePos = 0; // Drop oversized line safely
    }
  }

  if (estopActive() && (curLeft != 0 || curRight != 0)) {
    applyMotors(0, 0);
  }

  if (!watchdogTripped && (millis() - lastCmdMs > WATCHDOG_MS)) {
    applyMotors(0, 0);
    watchdogTripped = true;
  }
}
