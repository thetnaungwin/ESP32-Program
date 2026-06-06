#include <WiFi.h>
#include <HTTPClient.h>

#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Password.h>

// =====================
// WiFi
// =====================

const char* ssid = "Wokwi-GUEST";
const char* wifiPassword = "";

// =====================
// Supabase
// =====================

const char* SUPABASE_URL =
"https://zhhgbxiintqgbtffpbly.supabase.co";

const char* SUPABASE_KEY =
"eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6InpoaGdieGlpbnRxZ2J0ZmZwYmx5Iiwicm9sZSI6ImFub24iLCJpYXQiOjE3ODA0Nzk5NjMsImV4cCI6MjA5NjA1NTk2M30.JOiRJGYtl983m0o0kH4RTZpZ4KUtWQgNPYJJtelstHE";

// =====================
// Hardware Pins
// =====================

#define servoPin 15
#define buzzerPin 13

Servo servo;
LiquidCrystal_I2C lcd(0x27, 16, 2);

const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

byte rowPins[ROWS] = {23, 19, 18, 5};
byte colPins[COLS] = {17, 16, 4, 2};

Keypad keypad = Keypad(
  makeKeymap(keys),
  rowPins,
  colPins,
  ROWS,
  COLS
);

Password password = Password("95123");

String enteredPassword = "";

bool isDoorLocked = true;
int wrongAttempts = 0;

byte currentPasswordLength = 0;
const byte maxPasswordLength = 6;

// =====================
// Supabase Logging
// =====================

void logAttempt(String enteredPass, bool success) {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return;
  }

  HTTPClient http;

  String endpoint =
    String(SUPABASE_URL) +
    "/rest/v1/door_access_logs";

  http.begin(endpoint);

  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader(
    "Authorization",
    "Bearer " + String(SUPABASE_KEY)
  );

  String payload =
    "{\"entered_password\":\"" +
    enteredPass +
    "\",\"success\":" +
    String(success ? "true" : "false") +
    "}";

  int httpCode = http.POST(payload);

  Serial.print("Supabase HTTP Code: ");
  Serial.println(httpCode);

  String response = http.getString();

  Serial.println(response);

  http.end();
}

void successBeep() {
  tone(buzzerPin, 1000, 200);
  delay(250);
}

void errorBeep() {
  for (int i = 0; i < 3; i++) {
    tone(buzzerPin, 500, 200);
    delay(300);
  }
}

void alarmBeep() {
  tone(buzzerPin, 1200);
  delay(3000);
  noTone(buzzerPin);
}

// =====================
// LCD
// =====================

void displayMessage(
  String line1,
  String line2
) {

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(line1);

  lcd.setCursor(0, 1);
  lcd.print(line2);

  delay(2000);

  lcd.clear();
}

// =====================
// Reset Input
// =====================

void resetPasswordInput() {

  password.reset();

  enteredPassword = "";

  currentPasswordLength = 0;

  lcd.clear();
}

// =====================
// Door Functions
// =====================

void unlockDoor() {

  servo.write(180);

  successBeep();

  isDoorLocked = false;

  displayMessage(
    "ACCESS GRANTED",
    "DOOR OPEN"
  );
}

void lockDoor() {

  servo.write(10);

  successBeep();

  isDoorLocked = true;

  displayMessage(
    "DOOR LOCKED",
    "SECURE"
  );
}

// =====================
// Setup
// =====================

void setup() {

  Serial.begin(115200);

  servo.attach(servoPin);
  servo.write(10);

  pinMode(buzzerPin, OUTPUT);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0,0);
  lcd.print("Connecting");
  lcd.setCursor(0,1);
  lcd.print("WiFi...");

  WiFi.begin(
    ssid,
    wifiPassword
  );

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected");

  lcd.clear();
  lcd.print("WiFi Connected");

  delay(2000);

  lcd.clear();

  lcd.setCursor(0,0);
  lcd.print("SMART DOOR");

  lcd.setCursor(0,1);
  lcd.print("LOCK SYSTEM");

  delay(2000);

  lcd.clear();
}

// =====================
// Loop
// =====================

void loop() {

  lcd.setCursor(0,0);

  if (isDoorLocked) {
    lcd.print("DOOR LOCKED   ");
  }
  else {
    lcd.print("DOOR OPEN     ");
  }

  char key = keypad.getKey();

  if (key == NO_KEY) {
    return;
  }

  Serial.print("Key: ");
  Serial.println(key);

  // Clear Input
  if (key == '#') {

    resetPasswordInput();

    lcd.setCursor(0,1);
    lcd.print("INPUT CLEARED");

    delay(1000);

    lcd.clear();

    return;
  }

  // Submit Password
  if (key == '*') {

    Serial.print("Password: ");
    Serial.println(enteredPassword);

    if (password.evaluate()) {

      logAttempt(
        enteredPassword,
        true
      );

      wrongAttempts = 0;

      if (isDoorLocked) {
        unlockDoor();
      }
      else {
        lockDoor();
      }

    } else {

      logAttempt(
        enteredPassword,
        false
      );

      wrongAttempts++;

      errorBeep();

      displayMessage(
        "WRONG PASS",
        "TRY AGAIN"
      );

      if (wrongAttempts >= 3) {

        displayMessage(
          "WARNING!",
          "ALARM ACTIVE"
        );

        alarmBeep();

        wrongAttempts = 0;
      }
    }

    resetPasswordInput();

    return;
  }

  // Add Character
  if (currentPasswordLength < maxPasswordLength) {

    password.append(key);

    enteredPassword += key;

    lcd.setCursor(
      currentPasswordLength,
      1
    );

    lcd.print("*");

    currentPasswordLength++;
  }
}