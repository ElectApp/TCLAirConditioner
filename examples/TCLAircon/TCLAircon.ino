/**
 * TCL Air Conditioner Control Example
 * For ESP8266/ESP32 using Arduino IDE
 * 
 * This example shows how to use the TCLAirConditioner library
 * to control a TCL air conditioner via UART communication
 */

#include "TCLAirConditioner.h"


// Create TCL AC instance using Serial2 (ESP32) or SoftwareSerial (ESP8266)
#define LED_PIN 18
#define TCL_RXD 16
#define TCL_TXD 17
#define TCL_PORT Serial2
TCLAirConditioner tcl(TCL_PORT);

#define SetLed(x)         digitalWrite(LED_PIN, x==0)
#define ToggleLed()       SetLed(!digitalRead(LED_PIN)) //Toggle

bool displayOn = false;

void setup() {
  pinMode(LED_PIN, OUTPUT);

  Serial.begin(115200);
  Serial.println("TCL Air Conditioner Control Example");
  SetLed(1);

  // Initialize TCL AC communication
  tcl.begin(TCL_RXD, TCL_TXD);  // Serial2 will be initialized automatically
  Serial.println("Using Serial2 for ESP32");

  // Configure settings
  tcl.enableBeeper(true);     // Enable beeper sounds
  tcl.enableDisplay(true);    // Enable AC display
  tcl.enableForceMode(true);  // Enable immediate command sending

  // Set callback functions
  tcl.onDataReceived(onACDataReceived);
  tcl.onWiFiResetRequest(onWiFiResetRequest);
}

void loop() {
  // Process TCL AC communication
  tcl.loop();

  // Handle serial commands
  handleSerialCommands();
}

void handleSerialCommands() {

  if (Serial.available() > 0) {
    char cmd = Serial.read();

    switch (cmd) {
      case '1':
        Serial.println("Turning AC ON");
        tcl.setPower(true);
        break;

      case '2':
        Serial.println("Turning AC OFF");
        tcl.setPower(false);
        break;

      case '3':
        Serial.println("Setting COOL mode");
        tcl.setMode(TCLMode::COOL);
        break;

      case '4':
        Serial.println("Setting AUTO mode");
        tcl.setMode(TCLMode::AUTO);
        break;

      case '5':
        Serial.println("Setting fan to LV_1");
        tcl.setFanMode(TCLFanMode::LV_1);
        break;

      case '6':
        Serial.println("Setting fan to LV_5");
        tcl.setFanMode(TCLFanMode::LV_5);
        break;

      case '7':
        Serial.println("Setting fan to TURBO");
        tcl.setFanMode(TCLFanMode::TURBO);
        break;

      case 'q':
        Serial.println("Setting fan to QUIET");
        tcl.setFanMode(TCLFanMode::QUIET);
        break;

      case '8':
        Serial.println("Setting fan to AUTO");
        tcl.setFanMode(TCLFanMode::AUTO);
        break;

      case '9':
        Serial.println("Setting swing OFF");
        tcl.setSwingMode(TCLSwingMode::OFF);
        break;

      case '0':
        Serial.println("Setting swing VERTICAL");
        tcl.setSwingMode(TCLSwingMode::VERTICAL);
        break;

      case 't':
        Serial.println("Setting temperature to 25°C");
        tcl.setTargetTemp(25);
        break;

      case 'f':
        Serial.println("Setting FAN only mode");
        tcl.setMode(TCLMode::FAN_ONLY);
        break;

      case 'd':
        Serial.println("Setting display OFF");
        tcl.enableDisplay(false);
        break;

      default:
        //Serial.println("Unknown command");
        break;
    }
  }
}

// Callback function when data is received from AC
void onACDataReceived(uint8_t reqCode, uint8_t resultCode) {
  Serial.printf("Data received from AC: reqCode=%02X, result=%02X\n", reqCode, resultCode);
  const TCLStatus status = tcl.getStatus();
  
  // แสดง errorCode แบบ binary 8-bit
  char buf[9];
  for (int i = 7; i >= 0; i--) {
    buf[7 - i] = (status.errorCode & (1 << i)) ? '1' : '0';
  }
  buf[8] = '\0';

  Serial.printf(
    "ErrorCode (0x%02X): %s, Current: %.2f °C, Target: %d °C, PowerOn: %u, Mode: %u, Fan: %u, Swing: %u, Preset: %u, DisplayOn: %u\n",
    status.errorCode,
    buf,
    status.currentTemp,
    status.targetTemp,
    (uint8_t)status.powerOn,
    (uint8_t)status.mode,
    (uint8_t)status.fanMode,
    (uint8_t)status.swingMode,
    (uint8_t)status.preset,
    (uint8_t)status.displayOn);
}

void onWiFiResetRequest() {
  Serial.println("User request to reset the Wi-Fi settings");
}