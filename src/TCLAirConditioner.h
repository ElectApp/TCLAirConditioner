/**
 * TCL Air Conditioner UART Library for Arduino ESP8266/ESP32
 * Converted from ESPHome component
 * 
 * V1.1.0 - Implement a Wi-Fi reset feature
 * Method#0 วิธีการ Reset network ตามต้นฉบับของ TCL **ตอนนี้ (28/02/2026) ยังไม่รู้ว่าจะส่งเฟรมอะไรกลับไปเพื่อเคลียร์สถานะ (this->dataRX[15] = 0x80)
 * 1. ปิดและเปิดเบรกเกอร์แอร์ใหม่
 * 2. กดปุ่ม MODE + ^ ค้างไว้จนได้ยินเสียงปิ๊ป 2 ครั้ง
 * 3. หน้าจอจะขึ้น CF ค้างยาว
 * 4. ปิดและเปิดเบรกเกอร์แอร์ใหม่ เพื่อเคลียร์สถานะและทำให้ Wi-Fi module สื่อสารกับ Controller ได้ปกติ
 * 
 * Method#1 วิธีการ Reset network อันใหม่ [แนะนำให้ใช้วิธีนี้เพื่อความเสถียรและไม่ต้องปิด/เปิดเบรกเกอร์ใหม่]
 * 1. เปิดแอร์ + เปิดหน้าจอ + เปลี่ยน Setpoint จากค่าอื่นไปเป็น 31
 * 2. กดปุ่ม Display ค้างไว้จนหน้าจอดับ
 * 3. กดปุ่ม Display ค้างไว้จนหน้าจอติด
 * 4. จอจะแสดง CF และ AP ตามลำดับ
 * 
 * V1.1.1 - แก้บัก Timeout ไม่คืนค่าใน Callback
 *
 * Original authors: Miguel Ãngel LÃ³pez, xaxexa
 * Arduino conversion: Claude AI Assistant
 * Maintenance: Somsak Elect
 */

#ifndef TCLAIRCONDITIONER_H
#define TCLAIRCONDITIONER_H

#include <Arduino.h>
#include <HardwareSerial.h>

// debug
//#define TCL_DEBUG Serial // TXD0, RXD0
#ifdef TCL_DEBUG
#define TCL_DEBUG_println(...) TCL_DEBUG.println(__VA_ARGS__)
#define TCL_DEBUG_print(...) TCL_DEBUG.print(__VA_ARGS__)
#define TCL_DEBUG_printf(...) TCL_DEBUG.printf(__VA_ARGS__)
#else
#define TCL_DEBUG_println(...)
#define TCL_DEBUG_print(...)
#define TCL_DEBUG_printf(...)
#endif

// Temperature constants
#define TCLAC_MIN_TEMPERATURE 16.0f
#define TCLAC_MAX_TEMPERATURE 31.0f

// Protocol masks and positions
#define SET_TEMP_MASK 0b00001111
#define MODE_POS 7
#define MODE_MASK 0b00000111
#define FAN_SPEED_POS 8
#define FAN_QUIET_POS 33
#define SWING_POS 10
#define SWING_MODE_MASK 0b01100000
#define FAN_SPEED_MASK 0b11110000

// Mode definitions
#define MODE_AUTO 0b00000101
#define MODE_COOL 0b00000001
#define MODE_DRY 0b00000011
#define MODE_FAN_ONLY 0b00000010
#define MODE_HEAT 0b00000100

// Fan speed definitions
#define FAN_AUTO 0b10000000
#define FAN_QUIET 0x80
#define FAN_LOW 0b10010000
#define FAN_MIDDLE 0b11000000
#define FAN_MEDIUM 0b10100000
#define FAN_HIGH 0b11010000
#define FAN_FOCUS 0b10110000
#define FAN_DIFFUSE 0b10000000

// Swing mode definitions
#define SWING_OFF 0b00000000
#define SWING_HORIZONTAL 0b00100000
#define SWING_VERTICAL 0b01000000
#define SWING_BOTH 0b01100000

// Request Code
#define RQ_GET_VALUES   0x04
#define RQ_SET_VALUES   0x03
#define RQ_SET_NETWORK  0x05

// Enums for different control modes
enum class TCLMode : uint8_t
{
  OFF = 0,
  COOL,
  FAN_ONLY,
  DRY,
  HEAT,
  AUTO
};

enum class TCLFanMode : uint8_t
{
  AUTO = 0,
  QUIET,
  LV_1,
  LV_2,
  LV_3,
  LV_4,
  LV_5,
  TURBO
};

enum class TCLSwingMode : uint8_t
{
  OFF = 0,
  VERTICAL = 1,
  HORIZONTAL = 2,
  BOTH = 3
};

enum class TCLPreset : uint8_t
{
  NONE = 0,
  SLEEP,
  COMFORT,
  ECO
};

enum class VerticalSwingDirection : uint8_t
{
  UP_DOWN = 0,
  UPSIDE = 1,
  DOWNSIDE = 2
};

enum class HorizontalSwingDirection : uint8_t
{
  LEFT_RIGHT = 0,
  LEFTSIDE = 1,
  CENTER = 2,
  RIGHTSIDE = 3
};

enum class AirflowVerticalDirection : uint8_t
{
  LAST = 0,
  MAX_UP = 1,
  UP = 2,
  CENTER = 3,
  DOWN = 4,
  MAX_DOWN = 5
};

enum class AirflowHorizontalDirection : uint8_t
{
  LAST = 0,
  MAX_LEFT = 1,
  LEFT = 2,
  CENTER = 3,
  RIGHT = 4,
  MAX_RIGHT = 5
};

enum class TCLDisplay : uint8_t
{
  DP_OFF = 0,
  AP = 1,
  SA = 2,
  PP = 4,
  CF = 8
};

struct TCLStatus
{
  bool powerOn;
  float currentTemp;
  int16_t targetTemp;
  TCLMode mode;
  TCLFanMode fanMode;
  TCLSwingMode swingMode;
  TCLPreset preset;
  bool displayOn;
  uint8_t errorCode;
  float indoorCoilTemp;
  float outdoorCoilTemp;
};

struct TCLCommand
{
  bool powerOn;
  int targetTemp;
  TCLMode mode;
  TCLFanMode fanMode;
  TCLSwingMode swingMode;
  TCLPreset preset;
};

// Callback function types: result-> 0=OK, 1=Timeout, 2=Invalid CRC, 3=Abnormal Working (Please power OFF/ON A/C breaker)
typedef void (*TCLDataCallback)(uint8_t reqCode, uint8_t result);
typedef void (*TCLWiFiResetCallback)();

// Length
#define TCL_RX_MAX 65
#define TCL_TX_MAX 38
#define TCL_POLL_MAX 8

// Protocol constants
#define TCL_START_BYTE 0xBB
#define TCL_OFFSET_START 0
#define TCL_OFFSET_CMD 3
#define TCL_OFFSET_LENGTH 4
#define TCL_OFFSET_DATA 5
#define TCL_MIN_FRAME_SIZE 8

// Time
#define TCL_NW_TIMEOUT_M0   3000
#define TCL_NW_TIMEOUT_M1   8000

class TCLAirConditioner
{

public:
  // Constructor
  TCLAirConditioner(HardwareSerial &serial);

  // Setup and loop methods
  void begin(int8_t rxPin = -1, int8_t txPin = -1);
  void loop();

  // Control methods
  void setPower(bool on);
  void setMode(TCLMode mode);
  void setTargetTemp(int16_t temp);
  void setFanMode(TCLFanMode fanMode);
  void setSwingMode(TCLSwingMode swingMode);
  void setPreset(TCLPreset preset);

  // Advanced flap control
  void setVerticalAirflow(AirflowVerticalDirection direction);
  void setHorizontalAirflow(AirflowHorizontalDirection direction);
  void setVerticalSwingDirection(VerticalSwingDirection direction);
  void setHorizontalSwingDirection(HorizontalSwingDirection direction);

  // Settings
  void enableBeeper(bool enable);
  void enableDisplay(bool enable);
  void enableForceMode(bool enable);
  void setPollInterval(unsigned long interval)
  {
    this->pollInterval = interval;
  }

  void setResponseTimeout(uint32_t timeout)
  {
    this->responseTimeout = timeout;
  }

  // Status getters
  TCLStatus getStatus() const { return this->status; }
  float getCurrentTemp() const { return this->status.currentTemp; }
  int16_t getTargetTemp() const { return this->status.targetTemp; }
  TCLMode getMode() const { return this->status.mode; }
  TCLFanMode getFanMode() const { return this->status.fanMode; }
  TCLSwingMode getSwingMode() const { return this->status.swingMode; }
  TCLPreset getPreset() const { return this->status.preset; }
  bool isPowerOn() const {return this -> status.powerOn; } 
  uint8_t getErrorCode() const { return this->status.errorCode; }
  bool isDisplayOn() const { return this->status.displayOn; }

  // Callback setters
  void onDataReceived(TCLDataCallback callback) { this->_onDataReceived = callback; }

  void onWiFiResetRequest(TCLWiFiResetCallback callback) {
    this->_onWiFiReset = callback;
  }

  // Manual poll
  void requestStatus()
  {
    uint8_t data[] = {0xBB, 0x00, 0x01, 0x04, 0x02, 0x01, 0x00, 0xBD};
    this->sendData(&data[0], sizeof(data));
  }

  //แสดงซ้ำไม่ได้ยกเว้น CF
  void setDisplay0(uint8_t dp)
  {
    uint8_t data[15] = {0xBB, 0, 0x01, 0x05, 0x09, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    data[13] = dp;
    data[14] = this->calculateCRC8(&data[0], sizeof(data)-1);
    this->sendData(&data[0], sizeof(data));
  }

  void setDisplay(TCLDisplay dp)
  {
    this->setDisplay0(static_cast<uint8_t>(dp));
  }

  void showAP() 
  {
    TCL_DEBUG_println("[Display] show AP...");
    this->setDisplay(TCLDisplay::AP);
  }

  void showSA() 
  {
    TCL_DEBUG_println("[Display] show SA...");
    this->setDisplay(TCLDisplay::SA);
  }

  void showPP() 
  {
    TCL_DEBUG_println("[Display] show PP...");
    this->setDisplay(TCLDisplay::PP);
  }

  void showCF()
  {
    TCL_DEBUG_println("[Display] show CF...");
    this->setDisplay(TCLDisplay::CF);
  }

  // Convert byte to mode
  TCLMode toTCLMode(uint8_t val)
  {
    if (val <= static_cast<uint8_t>(TCLMode::AUTO))
    {
      return static_cast<TCLMode>(val);
    }
    return TCLMode::OFF;
  }

  TCLPreset toTCLPreset(uint8_t val)
  {
    if (val <= static_cast<uint8_t>(TCLPreset::COMFORT))
    {
      return static_cast<TCLPreset>(val);
    }
    return TCLPreset::NONE;
  }

private:
  HardwareSerial *_serial;

  // Data buffers
  uint8_t dataTX[TCL_TX_MAX];
  uint8_t dataRX[TCL_RX_MAX];

  uint16_t rx_cnt = 0;
  uint32_t rx_lastTime = 0;
  
  uint32_t tx_lastTime = 0; //>0 = Wait Response
  uint8_t lastReqestCode = 0;

  uint16_t lifeCnt = 0;

  // Current status
  TCLStatus status{
      false,
      25.0f,
      25,
      TCLMode::OFF,
      TCLFanMode::AUTO,
      TCLSwingMode::OFF,
      TCLPreset::NONE,
      0};

  // Command
  TCLCommand cmd{
      false,
      25,
      TCLMode::COOL,
      TCLFanMode::AUTO,
      TCLSwingMode::OFF,
      TCLPreset::NONE};
  bool cmdPending = false;

  // Settings
  bool beeperEnabled = true;
  bool displayEnabled = true;
  bool forceModeEnabled = true;
  AirflowVerticalDirection verticalDirection = AirflowVerticalDirection::CENTER;
  AirflowHorizontalDirection horizontalDirection = AirflowHorizontalDirection::CENTER;
  VerticalSwingDirection verticalSwingDirection = VerticalSwingDirection::UP_DOWN;
  HorizontalSwingDirection horizontalSwingDirection = HorizontalSwingDirection::LEFT_RIGHT;

  // Timing
  unsigned long lastPoll = 0;
  unsigned long pollInterval = 1000; //ถ้าตั้งมากกว่านี้ อาจดักการเปลี่ยนสถานะของปุ่มบน remote ไม่ทัน เมื่อมีการสลับไปมา
  uint32_t responseTimeout = 3000;

  // Callbacks
  TCLDataCallback _onDataReceived = nullptr;
  TCLWiFiResetCallback _onWiFiReset = nullptr;

  uint8_t _wifiResetRequested = 0, _wifiResetM0 = 0;
  uint32_t _wifiResetStarted = 0, _wifiResetDelay = 0, _wifiResetTimeout = TCL_NW_TIMEOUT_M1;
  
  TCLStatus oldStatus;

  // Private methods
  void readData();
  void sendCommand();
  void sendData(const uint8_t *message, uint16_t size);
  uint8_t calculateChecksum(const uint8_t *message, size_t size);

  void printHexArray(String key, const uint8_t *d, uint16_t len)
  {
#ifdef TCL_DEBUG
    // key += " = ";
    key += " [" + String(len) + "] = ";
    TCL_DEBUG.print(key);
    for (unsigned short i = 0; i < len; i++)
    {
      TCL_DEBUG.printf("%02X ", d[i]);
    }
    TCL_DEBUG.println();
#endif
  }

  bool IsTO(uint32_t start, uint32_t timeout)
  {
    uint32_t now = millis();
    // In case data overflow
    return (now < start) || ((now - start) > timeout);
    // return ((uint16_t)abs(now-start)) > timeout;
  }

  uint8_t frameReceiving();

  void copyStatusToCmd()
  {
    this->cmd.powerOn = this->status.powerOn;
    this->cmd.targetTemp = this->status.targetTemp;
    this->cmd.mode = this->status.mode;
    this->cmd.fanMode = this->status.fanMode;
    this->cmd.swingMode = this->status.swingMode;
    this->cmd.preset = this->status.preset;
  }

  void copyCmdToStatus()
  {
    this->status.powerOn = this->cmd.powerOn;
    this->status.targetTemp = this->cmd.targetTemp;
    this->status.mode = this->cmd.mode;
    this->status.fanMode = this->cmd.fanMode;
    this->status.swingMode = this->cmd.swingMode;
    this->status.preset = this->cmd.preset;
  }

  float getActualTempValue(uint8_t highByte, uint8_t lowByte = 0) 
  {
    return float(((highByte << 8) | lowByte) / 374.0 - 32.0) / 1.8;
  }

    /**
   * ฟังก์ชันคำนวณ CRC8 สำหรับโปรโตคอล TCL (Display/Status Frame)
   * พหุนาม (Polynomial): 0x01 (x^8 + 1)
   * ค่าเริ่มต้น (Initial Value): 0x00
   */
  uint8_t calculateCRC8(const uint8_t *data, size_t length) {
    uint8_t crc = 0x00; // Initial value

    for (size_t i = 0; i < length; i++) {
      crc ^= data[i]; // XOR ไบต์ปัจจุบันเข้ากับค่า CRC

      for (uint8_t bit = 0; bit < 8; bit++) {
        if (crc & 0x80) { // ถ้าบิตซ้ายสุด (MSB) เป็น 1
          crc = (crc << 1) ^ 0x01; // เลื่อนบิตไปทางซ้ายแล้ว XOR กับ Poly 0x01
        } else {
          crc <<= 1; // ถ้าเป็น 0 ให้เลื่อนบิตไปทางซ้ายเฉยๆ
        }
      }
    }
    return crc;
  }

  void setWifiResetToStep(uint8_t step) {
    this->_wifiResetRequested = step;
    this->_wifiResetStarted = millis();
    TCL_DEBUG_printf("[Reset Network] in step %u\n", step);    
  }
};

#endif // TCLAIRCONDITIONER_H