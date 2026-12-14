#include <Wire.h>
#include <Adafruit_MLX90614.h>

// ---------------- PIN CONFIGURATION (same as your code) ----------------
#define TRIG_PIN    5
#define ECHO_PIN    18
#define BUZZER_PIN  19
#define LED_PIN     23
#define SDA_PIN     21
#define SCL_PIN     22
#define BUTTON_PIN  12      // optional: button to GND resets Original Level

// 1 = buzzer sounds when pin is HIGH, 0 = sounds when pin is LOW
#define BUZZER_ON_LEVEL  1

// ---------------- SYSTEM CONFIGURATION ----------------
#define DROP_ALERT_CM   2.0     // alarm if water level drops more than this
#define RECOVER_CM      1.0     // alarm clears when drop is less than this
#define CONFIRM_READS   2       // readings in a row before alarm
#define START_DELAY_MS  5000    // time to place sensor before Original Level is taken
#define SAMPLE_TIME     500
#define BLINK_TIME      250

Adafruit_MLX90614 mlx = Adafruit_MLX90614();

float currentLevel  = NAN;
float originalLevel = NAN;
float levelChange   = 0;      // negative = level dropped
float objectTemp    = NAN;
float ambientTemp   = NAN;

bool mlxReady = false;
bool alarmTriggered = false;
bool blinkState = false;
int  overCount = 0;

unsigned long lastSample = 0;
unsigned long lastBlink = 0;

// ---------------- BUZZER / LED ----------------
void buzzerWrite(bool on) {
  digitalWrite(BUZZER_PIN, (on == (BUZZER_ON_LEVEL == 1)) ? HIGH : LOW);
}

void outputsOff() {
  buzzerWrite(false);
  digitalWrite(LED_PIN, LOW);
}

void updateAlarm() {
  if (alarmTriggered) {
    if (millis() - lastBlink >= BLINK_TIME) {
      lastBlink = millis();
      blinkState = !blinkState;
      buzzerWrite(blinkState);
      digitalWrite(LED_PIN, blinkState);
    }
  } else {
    blinkState = false;
    outputsOff();
  }
}

// ---------------- ULTRASONIC ----------------
float readLevelOnce(float temperature) {
  float speedOfSound = 343.0;
  if (isfinite(temperature) && temperature >= -40 && temperature <= 85) {
    speedOfSound = 331.3 + (0.606 * temperature);
  }

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return NAN;

  float result = duration * speedOfSound / 20000.0;   // cm
  if (result < 2 || result > 400) return NAN;
  return result;
}

// median of 5 readings removes glitches
float readLevel(float temperature) {
  float v[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float r = readLevelOnce(temperature);
    if (isfinite(r)) v[n++] = r;
    delay(30);
  }
  if (n == 0) return NAN;
  for (int i = 0; i < n - 1; i++)
    for (int j = i + 1; j < n; j++)
      if (v[j] < v[i]) { float t = v[i]; v[i] = v[j]; v[j] = t; }
  return v[n / 2];
}

void readTemps() {
  if (mlxReady) {
    ambientTemp = mlx.readAmbientTempC();
    objectTemp  = mlx.readObjectTempC();
  }
}

// ---------------- BASELINE ----------------
void setOriginalLevel() {
  readTemps();
  float l = readLevel(ambientTemp);
  if (!isfinite(l)) {
    Serial.println("No echo - cannot set Original Level. Check sensor position.");
    return;
  }
  originalLevel = l;
  alarmTriggered = false;
  overCount = 0;
  outputsOff();

  Serial.println();
  Serial.println("===== NEW ORIGINAL LEVEL =====");
  Serial.print("Original Level: ");
  Serial.print(originalLevel, 2);
  Serial.println(" cm");
  Serial.println("==============================");
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  digitalWrite(TRIG_PIN, LOW);
  outputsOff();

  Wire.begin(SDA_PIN, SCL_PIN);
  mlxReady = mlx.begin();
  Serial.println(mlxReady ? "MLX90614 detected." : "ERROR: MLX90614 not detected (using 343 m/s).");

  Serial.println("==========================");
  Serial.println("SMART CAP FUEL MONITOR");
  Serial.println("==========================");

  // Test buzzer and LED
  buzzerWrite(true);
  digitalWrite(LED_PIN, HIGH);
  delay(300);
  outputsOff();

  Serial.println("Place the sensor over the water now...");
  delay(START_DELAY_MS);

  setOriginalLevel();
  Serial.println("Type 'r' in Serial Monitor or press the D12 button to reset Original Level.");
}

// ---------------- LOOP ----------------
void loop() {
  updateAlarm();

  // Reset via button
  if (digitalRead(BUTTON_PIN) == LOW) {
    delay(50);
    if (digitalRead(BUTTON_PIN) == LOW) {
      setOriginalLevel();
      while (digitalRead(BUTTON_PIN) == LOW) { updateAlarm(); delay(10); }
    }
  }

  // Reset via Serial Monitor
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'r' || c == 'R') setOriginalLevel();
  }

  unsigned long now = millis();
  if (now - lastSample < SAMPLE_TIME) return;
  lastSample = now;

  readTemps();
  currentLevel = readLevel(ambientTemp);

  if (!isfinite(originalLevel)) {
    setOriginalLevel();
    return;
  }

  if (!isfinite(currentLevel)) {
    Serial.println("No echo - check sensor position/wiring");
    return;
  }

  // Sensor-to-surface distance GROWS when the water level DROPS
  float drop = currentLevel - originalLevel;     // positive = level dropped
  levelChange = -drop;                           // negative = level dropped

  if (!alarmTriggered) {
    if (drop > DROP_ALERT_CM) overCount++;
    else overCount = 0;

    if (overCount >= CONFIRM_READS) {
      alarmTriggered = true;
      blinkState = true;
      lastBlink = millis();
      buzzerWrite(true);
      digitalWrite(LED_PIN, HIGH);
    }
  } else {
    if (drop < RECOVER_CM) {
      alarmTriggered = false;
      overCount = 0;
      outputsOff();
    }
  }

  Serial.println("--------------------------");
  Serial.print("Original Level : "); Serial.print(originalLevel, 2); Serial.println(" cm");
  Serial.print("Current Level  : "); Serial.print(currentLevel, 2);  Serial.println(" cm");
  Serial.print("Level Change   : "); Serial.print(levelChange, 2);   Serial.println(" cm");
  Serial.print("Ambient Temp   : "); Serial.print(ambientTemp, 2);   Serial.println(" C");
  Serial.print("Object Temp    : "); Serial.print(objectTemp, 2);    Serial.println(" C");

  if (alarmTriggered) Serial.println("WARNING: FUEL LEVEL DROPPED!");
  Serial.print("Alarm Status   : ");
  Serial.println(alarmTriggered ? "ACTIVE" : "NORMAL");
}