#define BLYNK_PRINT Serial 
#define BLYNK_TEMPLATE_ID "TMPL3bJRYg10_"
#define BLYNK_TEMPLATE_NAME "WATER QUALITY SYSTEM"
#define BLYNK_AUTH_TOKEN "3GQ9j31ro48_0wvybQc2ZQ5Wi2IrLBQd"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// --- WIFI CREDENTIALS ---
char ssid[] = "Nothing Phone 3a";
char pass[] = "36279b8a";

// --- OLED SPI PINS ---
#define OLED_MOSI 23
#define OLED_CLK  18
#define OLED_DC    2
#define OLED_CS    5
#define OLED_RESET 4
Adafruit_SSD1306 display(128, 64, OLED_MOSI, OLED_CLK, OLED_DC, OLED_RESET, OLED_CS);

// --- SENSOR PINS ---
const int phPin = 34;
const int tdsPin = 35;
const int turbPin = 32;
const int tempPin = 15;
const int tdsPowerPin = 13;

// --- OBJECTS ---
OneWire oneWire(tempPin);
DallasTemperature sensors(&oneWire);
BlynkTimer timer;

// --- CALIBRATION ---
const float phNeutralVoltage = 2.22; 
const float phSlope = 4.5;
const float tdsCalibration = 0.45;
const float VREF = 3.3;
const float ADC_RES = 4095.0;

// --- TURBIDITY BUFFER ---
const int numSamples = 15;
int sensorSamples[numSamples];
int sampleIndex = 0;
long sampleSum = 0;

void sendSensorData() {
  // 1. READ TEMPERATURE
  sensors.requestTemperatures(); 
  float temperature = sensors.getTempCByIndex(0);

  // 2. READ pH (With Power Isolation)
  digitalWrite(tdsPowerPin, LOW); 
  delay(200); 
  long phSum = 0;
  for(int i = 0; i < 15; i++) { phSum += analogRead(phPin); delay(5); }
  float phVolts = (phSum / 15.0) * (VREF / ADC_RES);
  float phValue = 7.2 - (phVolts - phNeutralVoltage) * phSlope;
  if(phValue < 0) phValue = 0; if(phValue > 14) phValue = 14;

  // 3. READ TDS & TURBIDITY (Power ON)
  digitalWrite(tdsPowerPin, HIGH); 
  delay(200); 
  long tdsSum = 0;
  for(int i = 0; i < 10; i++) { tdsSum += analogRead(tdsPin); delay(5); }
  float tdsVolts = (tdsSum / 10.0) * (VREF / ADC_RES);
  float tdsValue = (133.42 * pow(tdsVolts, 3) - 255.86 * pow(tdsVolts, 2) + 857.39 * tdsVolts) * tdsCalibration;
  
  int turbRaw = analogRead(turbPin);
  sampleSum -= sensorSamples[sampleIndex];
  sensorSamples[sampleIndex] = turbRaw;
  sampleSum += turbRaw;
  sampleIndex = (sampleIndex + 1) % numSamples;
  int avgTurb = sampleSum / numSamples;

  // --- 4. UPLOAD TO BLYNK VIRTUAL PINS ---
  if(Blynk.connected()) {
    Blynk.virtualWrite(V7, phValue);
    Blynk.virtualWrite(V2, (int)tdsValue);
    Blynk.virtualWrite(V4, temperature);
    Blynk.virtualWrite(V6, avgTurb);
  }

  // --- 5. UPDATE OLED ---
  display.clearDisplay();
  display.setTextColor(WHITE);
  
  // Header
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("NIMIL vp IoT: "); 
  display.print(Blynk.connected() ? "ON" : "OFF");
  display.drawLine(0, 9, 128, 9, WHITE);

  // pH and TDS
  display.setCursor(0, 14);
  display.print("pH:");
  display.setTextSize(2);
  display.print(phValue, 1);

  display.setTextSize(1);
  display.setCursor(68, 14);
  display.print("TDS:");
  display.setTextSize(2);
  display.print((int)tdsValue);

  display.drawLine(0, 31, 128, 31, WHITE);

  // Temp and Turbidity
  display.setTextSize(1);
  display.setCursor(0, 37);
  display.print("Temp: "); display.print(temperature, 1); display.print(" C");
  
  display.setCursor(0, 48);
  display.print("Turb: "); display.print(avgTurb);

  // Status
  display.setCursor(0, 57);
  if (phValue >= 6.5 && phValue <= 8.5 && tdsValue < 250) {
    display.print("STATUS: HEALTHY    ");
  } else {
    display.print("STATUS: UNHEALTHY");
  }
  display.display();
}

void setup() {
  Serial.begin(115200);
  
  // Temperature Software Hack
  pinMode(tempPin, INPUT_PULLUP); 
  sensors.begin(); 
  sensors.setResolution(9);
  sensors.setWaitForConversion(false);

  pinMode(phPin, INPUT);
  pinMode(tdsPin, INPUT);
  pinMode(turbPin, INPUT);
  pinMode(tdsPowerPin, OUTPUT); 

  if(!display.begin(SSD1306_SWITCHCAPVCC)) {
    Serial.println("SSD1306 allocation failed");
    for(;;);
  }
  
  for (int i = 0; i < numSamples; i++) sensorSamples[i] = 0;

  // Connection
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  timer.setInterval(2000L, sendSensorData);
}

void loop() {
  Blynk.run();
  timer.run();
}
