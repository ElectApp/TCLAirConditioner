/**
 * TCL Air Conditioner UART Library for Arduino ESP8266/ESP32
 * Implementation file
 */

#include "TCLAirConditioner.h"

TCLAirConditioner::TCLAirConditioner(HardwareSerial &serial) : _serial(&serial)
{
  // Initialize data arrays to zero
  memset(this->dataTX, 0, sizeof(this->dataTX));
  memset(this->dataRX, 0, sizeof(this->dataRX));

  // Other
  this->oldStatus = this->status;
}

void TCLAirConditioner::begin(int8_t rxPin, int8_t txPin)
{
  // Initial uart
  if (rxPin >= 0 && txPin >= 0)
  {
    this->_serial->begin(9600, SERIAL_8E1, rxPin, txPin);
  }
  else
  {
    this->_serial->begin(9600, SERIAL_8E1);
  }

  TCL_DEBUG_println("TCL Air Conditioner library initialized");

  // Action
  this->requestStatus();
}

void TCLAirConditioner::loop()
{
  uint32_t interval = this->pollInterval;
  // Frame receiving
  // uint8_t state = this->frameReceiving();

  // Check response
  if (this->tx_lastTime > 0)
  {
    // Frame receiving
    uint8_t state = this->frameReceiving();
  }
  else
  {

    //Show CF and AP *ไม่สามารถทำให้แสดงเฉพาะ AP ได้ ต้องใช้ CF มาแสดงสลับไปมา
    if(this->_wifiResetDelay==1 || IsTO(this->_wifiResetDelay, 5000)) {
      this->_wifiResetDelay = millis();
      switch (this->_wifiResetRequested)
      {
      case 2:
        this->_wifiResetRequested = 3;
        this->showCF();
        return;
      
      case 4:
        this->_wifiResetRequested = 5;
        this->showAP();
        return;
      }
    }

    //Action for beep no.1
    if(this->_wifiResetRequested == 6) {
      this->_wifiResetRequested = 7;
      this->cmd.powerOn = true;
      this->cmd.targetTemp = 25;
      this->displayEnabled = true;
      this->cmdPending = true;
    }

    // Command action
    if (this->cmdPending)
    {
      this->cmdPending = false;
      sendCommand();
      return;
    }
  }

  // Interval reading
  interval = this->pollInterval;
  if(this->_wifiResetRequested>0 && this->_wifiResetStarted>0) {
    if(this->IsTO(this->_wifiResetStarted, this->_wifiResetTimeout)) {
      this->_wifiResetRequested = 0;
      this->_wifiResetStarted = 0;
      this->_wifiResetDelay = 0;
      TCL_DEBUG_println("Reset Network Timeout!");
    } else {
      interval = 500;
    }
  }
  if (interval>0 && this->IsTO(this->lastPoll, interval))
  {
    this->lastPoll = millis();
    //this->requestStatus();
    if(this->_wifiResetRequested<2 || this->_wifiResetRequested==20) this->requestStatus();
  }
}

uint8_t TCLAirConditioner::frameReceiving()
{
  uint8_t state = 0;
  // Trige loop
  if (this->rx_cnt == 0)
  {
    if (this->_serial->available() > 0)
    {
      this->dataRX[0] = this->_serial->read();
      this->rx_cnt = this->dataRX[0] == TCL_START_BYTE ? 1 : 0;
      this->rx_lastTime = millis();
    }
  }
  else
  {
    // Get data
    while (!this->IsTO(this->rx_lastTime, 20))
    {
      while (this->_serial->available() > 0)
      {
        if (this->rx_cnt < sizeof(this->dataRX))
        {
          // Add
          this->dataRX[this->rx_cnt] = this->_serial->read();
          this->rx_cnt++;
        }
        else
        {
          // Clear
          this->dataRX[this->rx_cnt] = this->_serial->read();
        }
        // Save time
        this->rx_lastTime = millis();
      }
    }
  }

  // Check
  if (this->rx_cnt > TCL_MIN_FRAME_SIZE)
  {
    // Verify
    this->printHexArray("RX", &this->dataRX[0], this->rx_cnt);
    uint8_t crc = this->calculateChecksum(&this->dataRX[0], this->rx_cnt);
    if (crc == this->dataRX[this->rx_cnt - 1])
    {
      // OK
      state = 1;
      switch (dataRX[TCL_OFFSET_CMD])
      {
      case RQ_GET_VALUES:
        this->readData();
        break;
      
      case RQ_SET_VALUES:
        //Method#0 วิธีการ Reset network ตามต้นฉบับของ TCL **ตอนนี้ (28/02/2026) ยังไม่รู้ว่าจะส่งเฟรมอะไรกลับไปเพื่อเคลียร์สถานะ (this->dataRX[15] = 0x80)
        // 1. ปิดและเปิดเบรกเกอร์แอร์ใหม่
        // 2. กดปุ่ม MODE + ^ ค้างไว้จนได้ยินเสียงปิ๊ป 2 ครั้ง
        // 3. หน้าจอจะขึ้น CF ค้างยาว
        // 4. ปิดและเปิดเบรกเกอร์แอร์ใหม่ เพื่อเคลียร์สถานะและทำให้ Wi-Fi module สื่อสารกับ Controller ได้ปกติ
        if(this->dataRX[15]==0x80) { 
          if(this->_wifiResetM0==0) {
            //Callback จะทริกแค่ครั้งแรก
            TCL_DEBUG_println("[Reset Network] callback by M0");
            if(this->_onWiFiReset != nullptr) this->_onWiFiReset();             
          }
          this->_wifiResetM0 = 1;
          this->_wifiResetTimeout = TCL_NW_TIMEOUT_M0;
          state = 4;
        } else {
          //กรณีสื่อสารปกติ this->dataRX[15] = 0x00 ตลอดเวลา
          this->_wifiResetM0 = 0;
          this->_wifiResetTimeout = TCL_NW_TIMEOUT_M1;
        }

        if((this->_wifiResetM0==1 && this->_wifiResetRequested==0) || (this->_wifiResetM0==0 && this->_wifiResetRequested==7)) {
          //Prepare to show CF
          this->_wifiResetDelay = 1;
          setWifiResetToStep(2);
        }
        break;
      case RQ_SET_NETWORK:
        switch (this->_wifiResetRequested)
        {
        case 3:
          setWifiResetToStep(4);
          TCL_DEBUG_println("[Reset Network] callback by M1");
          if(this->_onWiFiReset != nullptr) this->_onWiFiReset();   
          break;
        
        case 5:
          //Clear
          this->_wifiResetRequested = 0;
          this->_wifiResetDelay = 0;
          //Callback
          // TCL_DEBUG_println("[Reset Network] callback!");
          // if(this->_onWiFiReset != nullptr) this->_onWiFiReset(); 
          break;
        }
        
        break;
      }

      // switch (this->lastReqestCode)
      // {
      // case RQ_GET_VALUES:
      //   this->readData();
        
      //   break;

      // case RQ_SET_VALUES:
      //   // OK
      //   //this->requestStatus();
      //   break;
      // }
    }
    else
    {
      // Invalid
      TCL_DEBUG_printf("Invalid checksum, %02X\n", crc);
      state = 3;
    }
    // Clear
    this->rx_cnt = 0;
  }

  // Check timeout
  if (this->tx_lastTime > 0 && IsTO(this->tx_lastTime, this->responseTimeout))
  {
    TCL_DEBUG_println("Response timeout!");
    state = 2;
  }

  if (state > 0)
  {
    // Clear
    this->tx_lastTime = 0;
    // Callback
    if (this->_onDataReceived)
    {
      // timeout: dataRX อาจเป็นศูนย์ ให้ใช้ lastReqestCode แทน
      if (state == 2) // Timeout
      {
        this->_onDataReceived(this->lastReqestCode, 1); // result=1: Timeout
      }
      else if (this->lastReqestCode == dataRX[TCL_OFFSET_CMD])
      {
        this->_onDataReceived(this->lastReqestCode, state - 1);
      }
    }
  }

  return state;
}

void TCLAirConditioner::readData()
{
  // Parse temperature data
  //this->status.currentTemp = float(((this->dataRX[17] << 8) | this->dataRX[18]) / 374.0 - 32.0) / 1.8;
  this->status.currentTemp = this->getActualTempValue(this->dataRX[17], this->dataRX[18]);
  this->status.targetTemp = (this->dataRX[FAN_SPEED_POS] & SET_TEMP_MASK) + 16;

  // ทดสอบโดยใช้ Room sensor (Current temp) และ Coil sensor (byte 30) จุ่มน้ำพร้อมกัน วัดอุณหภูมิน้ำด้วย Thermal Imager
  // 1. ไม่ได้จุ่มน้ำ
  // - Current Temp 24.3 °C, Coil 107, น้ำ 24.4 °C
  // 2. น้ำอุ่น
  // - Current Temp 39.2 °C, Coil 150, น้ำ 40.1 °C
  // 3. น้ำร้อน
  // - Current Temp 55.2 °C, Coil 190, น้ำ 54.3 °C
  this->status.indoorCoilTemp = this->getActualTempValue(this->dataRX[30]);
  this->status.outdoorCoilTemp = this->getActualTempValue(this->dataRX[31]);; //Byte index Not sure

  // Power ON/OFF: bit no.4
  this->status.powerOn = (this->dataRX[MODE_POS] >> 4) & 1;

  // Display ON/OFF
  this->status.displayOn = (this->dataRX[MODE_POS] >> 5) & 1;

  // Parse mode data
  uint8_t modeswitch = MODE_MASK & this->dataRX[MODE_POS];
  this->status.mode = this->toTCLMode(modeswitch);

  // Parse fan mode
  uint8_t fanspeedswitch = FAN_SPEED_MASK & this->dataRX[FAN_SPEED_POS];
  if (this->dataRX[FAN_QUIET_POS] & FAN_QUIET)
  {
    this->status.fanMode = TCLFanMode::QUIET;
  }
  else if (this->dataRX[MODE_POS] & FAN_DIFFUSE)
  {
    this->status.fanMode = TCLFanMode::TURBO;
  }
  else
  {
    switch (fanspeedswitch)
    {
    case FAN_AUTO:
      this->status.fanMode = TCLFanMode::AUTO;
      break;
    case FAN_LOW:
      this->status.fanMode = TCLFanMode::LV_1;
      break;
    case FAN_MIDDLE:
      this->status.fanMode = TCLFanMode::LV_2;
      break;
    case FAN_MEDIUM:
      this->status.fanMode = TCLFanMode::LV_3;
      break;
    case FAN_HIGH:
      this->status.fanMode = TCLFanMode::LV_4;
      break;
    case FAN_FOCUS:
      this->status.fanMode = TCLFanMode::LV_5;
      break;
    default:
      this->status.fanMode = TCLFanMode::AUTO;
    }
  }

  // Parse swing mode
  uint8_t swingmodeswitch = SWING_MODE_MASK & this->dataRX[SWING_POS];
  switch (swingmodeswitch)
  {
  case SWING_OFF:
    this->status.swingMode = TCLSwingMode::OFF;
    break;
  case SWING_HORIZONTAL:
    this->status.swingMode = TCLSwingMode::HORIZONTAL;
    break;
  case SWING_VERTICAL:
    this->status.swingMode = TCLSwingMode::VERTICAL;
    break;
  case SWING_BOTH:
    this->status.swingMode = TCLSwingMode::BOTH;
    break;
  }

  // Parse preset
  this->status.preset = TCLPreset::NONE;
  if (this->dataRX[7] & (1 << 6))
  {
    this->status.preset = TCLPreset::ECO;
  }
  else if (this->dataRX[9] & (1 << 2))
  {
    this->status.preset = TCLPreset::COMFORT;
  }
  else if (this->dataRX[19] & (1 << 0))
  {
    this->status.preset = TCLPreset::SLEEP;
  }

  // Error Code (Binary)
  this->status.errorCode = this->dataRX[16];

  // Save last
  if (!this->cmdPending)
  {
    //Check sequence for network reset
    //Method#1 วิธีการ Reset network อันใหม่
    // 1. เปิดแอร์ + เปิดหน้าจอ + เปลี่ยน Setpoint จากค่าอื่นไปเป็น 31
    // 2. กดปุ่ม Display ค้างไว้จนหน้าจอดับ
    // 3. กดปุ่ม Display ค้างไว้จนหน้าจอติด
    // 4. จอจะแสดง CF และ AP ตามลำดับ
    if(this->lifeCnt>0 && this->oldStatus.targetTemp != this->status.targetTemp && this->status.targetTemp==31 && this->status.powerOn && this->status.displayOn) {
      this->_wifiResetDelay = 0;
      this->_wifiResetTimeout = TCL_NW_TIMEOUT_M1;
      TCL_DEBUG_println("[Reset Network] started by M1!");
      setWifiResetToStep(1);
    }

    switch (this->_wifiResetRequested)
    {
    case 1:
      if(!this->status.displayOn) {
        setWifiResetToStep(20);
      }
      break;
    
    case 20:
      if(this->status.displayOn) {
        setWifiResetToStep(6);
      }      
      break;
    }

    //TCL_DEBUG_println("Copy status to cmd...");
    copyStatusToCmd();
  }

  //Copy
  this->oldStatus.powerOn = this->status.powerOn;
  this->oldStatus.targetTemp = this->status.targetTemp;
  this->oldStatus.mode = this->status.mode;
  this->oldStatus.fanMode = this->status.fanMode;
  this->oldStatus.swingMode = this->status.swingMode;
  this->oldStatus.preset = this->status.preset;  
  this->oldStatus.displayOn = this->status.displayOn;

  //Cnt
  this->lifeCnt++;
}

void TCLAirConditioner::sendCommand()
{
  // Clear command bytes
  this->dataTX[7] = 0b00000000;
  this->dataTX[8] = 0b00000000;
  this->dataTX[9] = 0b00000000;
  this->dataTX[10] = 0b00000000;
  this->dataTX[11] = 0b00000000;
  this->dataTX[19] = 0b00000000;
  this->dataTX[32] = 0b00000000;
  this->dataTX[33] = 0b00000000;

  // Set beeper
  if (this->beeperEnabled)
  {
    this->dataTX[7] |= 0b00100000;
  }

  // On/Off
  if (this->cmd.powerOn)
  {
    this->dataTX[7] |= 0b00000100;
    // Set display (only if AC is on)
    if (this->displayEnabled)
    {
      this->dataTX[7] |= 0b01000000;
    }
  }

  // Set mode
  switch (this->cmd.mode)
  {
  case TCLMode::AUTO:
    this->dataTX[8] |= 0b00001000;
    break;
  case TCLMode::COOL:
  case TCLMode::OFF:
    this->dataTX[8] |= 0b00000011;
    break;
  case TCLMode::DRY:
    this->dataTX[8] |= 0b00000010;
    break;
  case TCLMode::FAN_ONLY:
    this->dataTX[8] |= 0b00000111;
    break;
  case TCLMode::HEAT:
    this->dataTX[8] |= 0b00000001;
    break;
  }

  // Set fan mode: byte no.10 = Speed level, no.8 = mode (quiet, turbo)
  switch (this->cmd.fanMode)
  {
  case TCLFanMode::AUTO:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000000;
    break;
  case TCLFanMode::QUIET:
    this->dataTX[8] |= 0b10000000;
    this->dataTX[10] |= 0b00000001;
    break;
  case TCLFanMode::LV_1:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000010;
    break;
  case TCLFanMode::LV_2:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000110;
    break;
  case TCLFanMode::LV_3:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000011;
    break;
  case TCLFanMode::LV_4:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000111;
    break;
  case TCLFanMode::LV_5:
    this->dataTX[8] |= 0b00000000;
    this->dataTX[10] |= 0b00000101;
    break;
  case TCLFanMode::TURBO:
    this->dataTX[8] |= 0b01000000;
    this->dataTX[10] |= 0b00000101; // High speed
    break;
  }

  // Set swing mode
  switch (this->cmd.swingMode)
  {
  case TCLSwingMode::OFF:
    this->dataTX[10] |= 0b00000000;
    this->dataTX[11] |= 0b00000000;
    break;
  case TCLSwingMode::VERTICAL:
    this->dataTX[10] |= 0b00111000;
    this->dataTX[11] |= 0b00000000;
    break;
  case TCLSwingMode::HORIZONTAL:
    this->dataTX[10] |= 0b00000000;
    this->dataTX[11] |= 0b00001000;
    break;
  case TCLSwingMode::BOTH:
    this->dataTX[10] |= 0b00111000;
    this->dataTX[11] |= 0b00001000;
    break;
  }

  // Set vertical swing direction
  switch (this->verticalSwingDirection)
  {
  case VerticalSwingDirection::UP_DOWN:
    this->dataTX[32] |= 0b00001000;
    break;
  case VerticalSwingDirection::UPSIDE:
    this->dataTX[32] |= 0b00010000;
    break;
  case VerticalSwingDirection::DOWNSIDE:
    this->dataTX[32] |= 0b00011000;
    break;
  }

  // Set horizontal swing direction
  switch (this->horizontalSwingDirection)
  {
  case HorizontalSwingDirection::LEFT_RIGHT:
    this->dataTX[33] |= 0b00001000;
    break;
  case HorizontalSwingDirection::LEFTSIDE:
    this->dataTX[33] |= 0b00010000;
    break;
  case HorizontalSwingDirection::CENTER:
    this->dataTX[33] |= 0b00011000;
    break;
  case HorizontalSwingDirection::RIGHTSIDE:
    this->dataTX[33] |= 0b00100000;
    break;
  }

  // Set vertical airflow direction
  switch (this->verticalDirection)
  {
  case AirflowVerticalDirection::LAST:
    this->dataTX[32] |= 0b00000000;
    break;
  case AirflowVerticalDirection::MAX_UP:
    this->dataTX[32] |= 0b00000001;
    break;
  case AirflowVerticalDirection::UP:
    this->dataTX[32] |= 0b00000010;
    break;
  case AirflowVerticalDirection::CENTER:
    this->dataTX[32] |= 0b00000011;
    break;
  case AirflowVerticalDirection::DOWN:
    this->dataTX[32] |= 0b00000100;
    break;
  case AirflowVerticalDirection::MAX_DOWN:
    this->dataTX[32] |= 0b00000101;
    break;
  }

  // Set horizontal airflow direction
  switch (this->horizontalDirection)
  {
  case AirflowHorizontalDirection::LAST:
    this->dataTX[33] |= 0b00000000;
    break;
  case AirflowHorizontalDirection::MAX_LEFT:
    this->dataTX[33] |= 0b00000001;
    break;
  case AirflowHorizontalDirection::LEFT:
    this->dataTX[33] |= 0b00000010;
    break;
  case AirflowHorizontalDirection::CENTER:
    this->dataTX[33] |= 0b00000011;
    break;
  case AirflowHorizontalDirection::RIGHT:
    this->dataTX[33] |= 0b00000100;
    break;
  case AirflowHorizontalDirection::MAX_RIGHT:
    this->dataTX[33] |= 0b00000101;
    break;
  }

  // Set preset
  switch (this->cmd.preset)
  {
  case TCLPreset::NONE:
    break;
  case TCLPreset::ECO:
    this->dataTX[7] |= 0b10000000;
    break;
  case TCLPreset::SLEEP:
    this->dataTX[19] |= 0b00000001;
    break;
  case TCLPreset::COMFORT:
    this->dataTX[8] |= 0b00010000;
    break;
  }

  // Set temperature
  this->dataTX[9] = 31 - this->cmd.targetTemp;

  // Set header and fixed bytes
  this->dataTX[0] = 0xBB; // Header
  this->dataTX[1] = 0x00;
  this->dataTX[2] = 0x01;
  this->dataTX[3] = 0x03; // Control command
  this->dataTX[4] = 0x20;
  this->dataTX[5] = 0x03;
  this->dataTX[6] = 0x01;

  // Set remaining fixed bytes
  this->dataTX[12] = 0x00;
  this->dataTX[13] = 0x01;
  this->dataTX[14] = 0x00;
  this->dataTX[15] = 0x00;
  this->dataTX[16] = 0x00;
  this->dataTX[17] = 0x00;
  this->dataTX[18] = 0x00;
  this->dataTX[20] = 0x00;
  this->dataTX[21] = 0x00;
  this->dataTX[22] = 0x00;
  this->dataTX[23] = 0x00;
  this->dataTX[24] = 0x00;
  this->dataTX[25] = 0x00;
  this->dataTX[26] = 0x00;
  this->dataTX[27] = 0x00;
  this->dataTX[28] = 0x00;
  this->dataTX[30] = 0x00;
  this->dataTX[31] = 0x00;
  this->dataTX[34] = 0x00;
  this->dataTX[35] = 0x00;
  this->dataTX[36] = 0x00;

  // Calculate and set checksum
  this->dataTX[37] = this->calculateChecksum(this->dataTX, sizeof(this->dataTX));

  // Send the command
  this->sendData(this->dataTX, sizeof(this->dataTX));
}

void TCLAirConditioner::sendData(const uint8_t *message, uint16_t size)
{
  this->printHexArray("TX", message, size);
  this->tx_lastTime = millis();
  this->lastReqestCode = size > 3 ? message[3]:0;
  this->_serial->write(message, size);
}

uint8_t TCLAirConditioner::calculateChecksum(const uint8_t *message, size_t size)
{
  uint8_t crc = 0;
  for (size_t i = 0; i < size - 1; i++)
  {
    crc ^= message[i];
  }
  return crc;
}

// Public control methods
void TCLAirConditioner::setPower(bool on)
{
  this->cmd.powerOn = on;
  this->cmdPending = true;
}

void TCLAirConditioner::setMode(TCLMode mode)
{
  this->cmd.mode = mode;
  this->cmdPending = true;
}

void TCLAirConditioner::setTargetTemp(int16_t temp)
{
  if (temp >= TCLAC_MIN_TEMPERATURE && temp <= TCLAC_MAX_TEMPERATURE)
  {
    this->cmd.targetTemp = temp;
    this->cmdPending = true;
  }
}

void TCLAirConditioner::setFanMode(TCLFanMode fanMode)
{
  this->cmd.fanMode = fanMode;
  this->cmdPending = true;
}

void TCLAirConditioner::setSwingMode(TCLSwingMode swingMode)
{
  this->cmd.swingMode = swingMode;
  this->cmdPending = true;
}

void TCLAirConditioner::setPreset(TCLPreset preset)
{
  this->cmd.preset = preset;
  this->cmdPending = true;
}

void TCLAirConditioner::setVerticalAirflow(AirflowVerticalDirection direction)
{
  this->verticalDirection = direction;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

void TCLAirConditioner::setHorizontalAirflow(AirflowHorizontalDirection direction)
{
  this->horizontalDirection = direction;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

void TCLAirConditioner::setVerticalSwingDirection(VerticalSwingDirection direction)
{
  this->verticalSwingDirection = direction;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

void TCLAirConditioner::setHorizontalSwingDirection(HorizontalSwingDirection direction)
{
  this->horizontalSwingDirection = direction;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

// Settings methods
void TCLAirConditioner::enableBeeper(bool enable)
{
  this->beeperEnabled = enable;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

void TCLAirConditioner::enableDisplay(bool enable)
{
  this->displayEnabled = enable;
  if (this->forceModeEnabled)
  {
    this->sendCommand();
  }
}

void TCLAirConditioner::enableForceMode(bool enable)
{
  this->forceModeEnabled = enable;
}