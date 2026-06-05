#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <LiquidCrystal_I2C.h>
#include <time.h>

// ---------------- WIFI ----------------
const char* ssid = "OPPO A31";
const char* password = "eb661ac43eeb";

// ---------------- FIREBASE ----------------
#define API_KEY "AIzaSyAPC04p91A_TIhgoh0n_WXjHnb3MrkNqgQ"

#define DATABASE_URL "https://energy-meter-d8287-default-rtdb.asia-southeast1.firebasedatabase.app"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ---------------- LCD ----------------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------- PINS ----------------
const int currentPin1 = 34;   // ACS712 5A
const int currentPin2 = 32;   // ACS712 30A
const int voltagePin = 35;

const int relay1 = 23;
const int relay2 = 33;

// ---------------- VARIABLES ----------------
float voltage = 0;
float current1 = 0;
float current2 = 0;
float power1 = 0;
float power2 = 0;
float energy1 = 0;
float energy2 = 0;

// ---------------- SENSOR CALIBRATION ----------------
float sensitivity1 = 0.200;     // ACS712 5A
float sensitivity2 = 0.075;     // ACS712 30A
float voltageCalibration = 88.0;

float offset1 = 0;
float offset2 = 0;

unsigned long lastEnergyTime = 0;
unsigned long previousMillis = 0;
unsigned long lcdTimer = 0;

bool showLoad1 = true;

// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  // ---------------- ADC SETTINGS ----------------
  analogSetPinAttenuation(34, ADC_11db);
  analogSetPinAttenuation(32, ADC_11db);
  analogSetPinAttenuation(35, ADC_11db);

  // ---------------- RELAY ----------------
  pinMode(relay1, OUTPUT);
  pinMode(relay2, OUTPUT);

  digitalWrite(relay1, HIGH);
  digitalWrite(relay2, HIGH);

  // ---------------- LCD ----------------
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0,0);
  lcd.print("Energy Meter");

  lcd.setCursor(0,1);
  lcd.print("Starting...");

  // ---------------- WIFI ----------------
  WiFi.begin(ssid, password);

  Serial.print("Connecting WiFi");

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED) {

    Serial.print(".");
    delay(500);

  }

  Serial.println();
  Serial.println("WiFi Connected");
  Serial.println(WiFi.localIP());

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("WiFi Connected");

  delay(2000);

  // ---------------- TIME SYNC ----------------
  configTime(0, 0, "pool.ntp.org");

  // ---------------- FIREBASE ----------------
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.println("Firebase Started");

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Firebase Ready");

  delay(2000);

  // ---------------- CURRENT SENSOR OFFSET ----------------

  long sum1 = 0;
  long sum2 = 0;

  for (int i = 0; i < 5000; i++) {

    sum1 += analogRead(currentPin1);
    sum2 += analogRead(currentPin2);

    delay(1);
  }

  offset1 = sum1 / 5000.0;
  offset2 = sum2 / 5000.0;

  Serial.println("Calibration Done");

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Calibration OK");

  delay(2000);

  lastEnergyTime = millis();
}

// =====================================================
// LOOP
// =====================================================

void loop() {

  // ---------------- VOLTAGE RMS ----------------

  float vSum = 0;

  for (int i = 0; i < 600; i++) {

    float adc = analogRead(voltagePin);

    float v = adc * (3.3 / 4095.0);

    vSum += v * v;
  }

  float vrms = sqrt(vSum / 600);

  voltage = vrms * voltageCalibration;

  if (voltage < 20)
    voltage = 0;

  // ---------------- CURRENT SENSOR 1 ----------------

  float cSum1 = 0;

  for (int i = 0; i < 1000; i++) {

    float adc = analogRead(currentPin1);

    float sensorVoltage = (adc - offset1) * (3.3 / 4095.0);

    float sample = sensorVoltage / sensitivity1;

    cSum1 += sample * sample;
  }

  current1 = sqrt(cSum1 / 1000);

  if (current1 < 0.20)
    current1 = 0;

  // ---------------- CURRENT SENSOR 2 ----------------

  float cSum2 = 0;

  for (int i = 0; i < 1000; i++) {

    float adc = analogRead(currentPin2);

    float sensorVoltage = (adc - offset2) * (3.3 / 4095.0);

    float sample = sensorVoltage / sensitivity2;

    cSum2 += sample * sample;
  }

  current2 = sqrt(cSum2 / 1000);

  if (current2 < 0.20)
    current2 = 0;

  // ---------------- POWER ----------------

  power1 = voltage * current1;
  power2 = voltage * current2;

  // ---------------- RELAY OFF CORRECTION ----------------

  if (digitalRead(relay1) == LOW) {

    current1 = 0;
    power1 = 0;
  }

  if (digitalRead(relay2) == LOW) {

    current2 = 0;
    power2 = 0;
  }

  // ---------------- ENERGY ----------------

  unsigned long now = millis();

  float hours = (now - lastEnergyTime) / 3600000.0;

  energy1 += power1 * hours;
  energy2 += power2 * hours;

  lastEnergyTime = now;

  // ---------------- OVER VOLTAGE PROTECTION ----------------

  if (voltage > 250) {

    digitalWrite(relay1, LOW);
    digitalWrite(relay2, LOW);

    Serial.println("High Voltage - Relay OFF");

  } else {

    digitalWrite(relay1, HIGH);
    digitalWrite(relay2, HIGH);
  }

  // ---------------- LCD DISPLAY ----------------

  if (millis() - lcdTimer > 10000) {

    lcdTimer = millis();

    showLoad1 = !showLoad1;

    lcd.clear();
  }

  if (showLoad1) {

    lcd.setCursor(0,0);
    lcd.print("L1 V:");
    lcd.print(voltage,0);
    lcd.print("V");

    lcd.setCursor(0,1);
    lcd.print("I:");
    lcd.print(current1,2);

    lcd.print(" P:");
    lcd.print(power1,0);

  } else {

    lcd.setCursor(0,0);
    lcd.print("L2 V:");
    lcd.print(voltage,0);
    lcd.print("V");

    lcd.setCursor(0,1);
    lcd.print("I:");
    lcd.print(current2,2);

    lcd.print(" P:");
    lcd.print(power2,0);
  }

  // ---------------- SERIAL MONITOR ----------------

  Serial.print("Voltage: ");
  Serial.print(voltage);

  Serial.print("V  Current1: ");
  Serial.print(current1);

  Serial.print("A  Power1: ");
  Serial.print(power1);

  Serial.print("W  Current2: ");
  Serial.print(current2);

  Serial.print("A  Power2: ");
  Serial.print(power2);

  Serial.println("W");

  // ---------------- FIREBASE UPDATE ----------------

  if (Firebase.ready() && millis() - previousMillis > 5000) {

    previousMillis = millis();

    bool ok = true;

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Voltage", voltage);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Current1", current1);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Power1", power1);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Energy1", energy1 / 1000);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Current2", current2);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Power2", power2);

    ok &= Firebase.RTDB.setFloat(&fbdo, "/EnergyMeter/Energy2", energy2 / 1000);

    if (ok) {

      Serial.println("Firebase Updated");

    } else {

      Serial.print("Firebase Error: ");
      Serial.println(fbdo.errorReason());
    }
  }

  delay(1000);
}