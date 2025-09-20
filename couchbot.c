// Simple test of USB Host Joystick
//
// This example is in the public domain

#include "USBHost_t36.h"

#define CAN_NUMBER CAN1

#include <VESC-BrushlessMotor.h>

// Define the VESC motor object with the VESC ID
VESCBrushlessMotor MotorLeft(10);
VESCBrushlessMotor MotorRight(11);

USBHost myusb;
USBHub hub1(myusb);
USBHIDParser hid1(myusb);

#define COUNT_JOYSTICKS 4
JoystickController joysticks[COUNT_JOYSTICKS] = {
  JoystickController(myusb), JoystickController(myusb),
  JoystickController(myusb), JoystickController(myusb)
};
int user_axis[64];
uint32_t buttons_prev = 0;

USBDriver *drivers[] = {&hub1, &joysticks[0], &joysticks[1], &joysticks[2], &joysticks[3], &hid1};
#define CNT_DEVICES (sizeof(drivers)/sizeof(drivers[0]))
const char * driver_names[CNT_DEVICES] = {"Hub1", "joystick[0D]", "joystick[1D]", "joystick[2D]", "joystick[3D]",  "HID1"};
bool driver_active[CNT_DEVICES] = {false, false, false, false};

// Lets also look at HID Input devices
USBHIDInput *hiddrivers[] = {&joysticks[0], &joysticks[1], &joysticks[2], &joysticks[3]};
#define CNT_HIDDEVICES (sizeof(hiddrivers)/sizeof(hiddrivers[0]))
const char * hid_driver_names[CNT_DEVICES] = {"joystick[0H]", "joystick[1H]", "joystick[2H]", "joystick[3H]"};
bool hid_driver_active[CNT_DEVICES] = {false};
bool show_changed_only = false;

uint8_t joystick_left_trigger_value[COUNT_JOYSTICKS] = {0};
uint8_t joystick_right_trigger_value[COUNT_JOYSTICKS] = {0};
uint64_t joystick_full_notify_mask = (uint64_t) - 1;

#define DISPLAY_SERIAL Serial8

int psAxis[64];
uint32_t buttons;


//=============================================================================
// Setup
//=============================================================================
void setup()
{
  //Serial1.begin(2000000);
  //Serial.begin(115200);
  //while (!Serial) ; // wait for Arduino Serial Monitor
  Serial.println("\n\nUSB Host Joystick Testing");
  myusb.begin();

  DISPLAY_SERIAL.begin(115200);

  MotorLeft.initCanBus(500000 , 16);
  MotorRight.initCanBus(500000 , 16);

  //FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS); 

  /*long long s = millis();
  while (1) {
    MotorLeft.PollCanBus();
    MotorLeft.setMotorDuty((((millis() - s) / 5000) % 2) ? 20 : 0);
    MotorRight.setMotorDuty((((millis() - s) / 5000) % 2) ? 20 : 0);
  }*/
}


//=============================================================================
// loop
//=============================================================================

long long last_print = 0;

void loop()
{
  myusb.Task();
  PrintDeviceListChanges();


  //int max_throttle = 350;
  int max_throttle = 50;

  MotorLeft.PollCanBus();
  MotorRight.PollCanBus();

  //Serial.printf("driver %d %d %d %d %d %d axis %d\n", (int)driver_active[0], (int)driver_active[1], (int)driver_active[2], (int)driver_active[3], (int)driver_active[4], (int)driver_active[5], psAxis[1]);


  char serial_buf[256];

  if (millis() - last_print > 10) {
    last_print = millis();
    float speed = 0.0;
    //float battery_voltage = (analogRead() / 1023.0);
    float battery_voltage = 0.0;
    snprintf(serial_buf, sizeof(serial_buf), "%f %f %f %f %f %f %f %f", (float)millis(), psAxis[0], psAxis[1], psAxis[2], psAxis[3], 0.0, speed, battery_voltage);
  }

  bool left_side  = ((buttons & 0x10) != 0) || ((buttons & 0x40) != 0);
  bool right_side = ((buttons & 0x20) != 0) || ((buttons & 0x80) != 0);

  if (driver_active[5]) {
    float fwd = (psAxis[1] - 127.0) / 128.0;
    float turn = (psAxis[2] - 127.0) / 128.0;

    turn *= 0.5;

    if (std::abs(fwd) < 0.05f) {
      fwd = 0.0f;
    }
    if (std::abs(turn) < 0.05f) {
      turn = 0.0f;
    }

    float max_throttle = 0.0;
    if (left_side && right_side) {
      max_throttle = 1.0;
    } else if (left_side || right_side) {
      max_throttle = 0.5;
    } else {
      max_throttle = 0.0;
    }

    float left = map(fwd - turn, -1.0f, 1.0f, max_throttle, -max_throttle);
    float right = map(fwd + turn, -1.0f, 1.0f, max_throttle, -max_throttle);
    left = std::clamp(left, -1.0f, 1.0f);
    right = std::clamp(right, -1.0f, 1.0f);
    MotorLeft.setMotorCurrent((int)(left * 25.0f));
    MotorRight.setMotorCurrent((int)(right * 25.0f));

    static int i = 0;
    if (++i > 10000) {
      i = 0;
      Serial.printf("%d, %d\n", (int)(left * 100.0f), (int)(right * 100.0f));
    }
  } else {
    MotorLeft.setMotorCurrent(0);
    MotorRight.setMotorCurrent(0);
  }

  /*if (driver_active[5]) {
    MotorLeft.setMotorSpeed(map(psAxis[1] - psAxis[2], -256, 256, max_throttle, -max_throttle));
    MotorRight.setMotorSpeed(map(psAxis[1] + psAxis[2], 0, 512, max_throttle, -max_throttle));
  } else {
    MotorLeft.setMotorSpeed(0);
    MotorRight.setMotorSpeed(0);
  }*/

  for (int joystick_index = 0; joystick_index < COUNT_JOYSTICKS; joystick_index++) {
    if (joysticks[joystick_index].available()) {
      uint64_t axis_mask = joysticks[joystick_index].axisMask();
      uint64_t axis_changed_mask = joysticks[joystick_index].axisChangedMask();
      buttons = joysticks[joystick_index].getButtons();
      uint8_t ltv;
      uint8_t rtv;

      //Serial.printf("changed: %d %llu\n", joystick_index, axis_changed_mask);

      for (uint8_t i = 0; i<64; i++) {
        psAxis[i] = joysticks[joystick_index].getAxis(i);
      }

      // axes are:
      // 0 - Left Stick, Right Positive
      // 1 - Left Stick, Down Positive
      // 2 - Right Stick, Right Positive
      // 3 - ???


      // buttons are:
      // X  - 1
      // A  - 2
      // B  - 4
      // Y  - 8
      // LB - 10
      // RB - 20
      // LT - 40
      // RT - 80
      // Back - 100
      // Start - 200
      // L - 400
      // R - 800

      Serial.printf("STATE: %d %d %d %d %x\n", psAxis[0], psAxis[1], psAxis[2], psAxis[3], buttons);
      
      switch (joysticks[joystick_index].joystickType()) {
        default:
          break;
        case JoystickController::PS4:
          printAngles();
          ltv = joysticks[joystick_index].getAxis(3);
          rtv = joysticks[joystick_index].getAxis(4);
          if ((ltv != joystick_left_trigger_value[joystick_index]) || (rtv != joystick_right_trigger_value[joystick_index])) {
            joystick_left_trigger_value[joystick_index] = ltv;
            joystick_right_trigger_value[joystick_index] = rtv;
            joysticks[joystick_index].setRumble(ltv, rtv);
          }
          break;

        case JoystickController::PS3:
          ltv = joysticks[joystick_index].getAxis(18);
          rtv = joysticks[joystick_index].getAxis(19);
          if ((ltv != joystick_left_trigger_value[joystick_index]) || (rtv != joystick_right_trigger_value[joystick_index])) {
            joystick_left_trigger_value[joystick_index] = ltv;
            joystick_right_trigger_value[joystick_index] = rtv;
            joysticks[joystick_index].setRumble(ltv, rtv,50);
          }
          break;

        case JoystickController::XBOXONE:
        case JoystickController::XBOX360:
          ltv = joysticks[joystick_index].getAxis(3);
          rtv = joysticks[joystick_index].getAxis(4);
          if ((ltv != joystick_left_trigger_value[joystick_index]) || (rtv != joystick_right_trigger_value[joystick_index])) {
            joystick_left_trigger_value[joystick_index] = ltv;
            joystick_right_trigger_value[joystick_index] = rtv;
            joysticks[joystick_index].setRumble(ltv, rtv,50);
            Serial.printf(" Set Rumble %d %d", ltv, rtv);
          }
          break;
      }
      if (buttons != buttons_prev) {
        if (joysticks[joystick_index].joystickType() == JoystickController::PS3) {
          //joysticks[joystick_index].setLEDs((buttons >> 12) & 0xf); //  try to get to TRI/CIR/X/SQuare
          uint8_t leds = 0;
          if (buttons & 0x8000) leds = 1;   //Srq
          if (buttons & 0x2000) leds = 2;   //Cir
          if (buttons & 0x1000) leds = 4;   //Tri
          if (buttons & 0x4000) leds = 8;   //X  //Tri
          joysticks[joystick_index].setLEDs(leds);
        } else {
          uint8_t lr = (buttons & 1) ? 0xff : 0;
          uint8_t lg = (buttons & 2) ? 0xff : 0;
          uint8_t lb = (buttons & 4) ? 0xff : 0;
          joysticks[joystick_index].setLEDs(lr, lg, lb);
        }
          buttons_prev = buttons;
      }

      joysticks[joystick_index].joystickDataClear();
    }
  }

}

//=============================================================================
// Show when devices are added or removed
//=============================================================================
void PrintDeviceListChanges() {
  for (uint8_t i = 0; i < CNT_DEVICES; i++) {
    if (*drivers[i] != driver_active[i]) {
      if (driver_active[i]) {
        Serial.printf("*** Device %s - disconnected ***\n", driver_names[i]);
        driver_active[i] = false;
      } else {
        Serial.printf("*** Device %s %x:%x - connected ***\n", driver_names[i], drivers[i]->idVendor(), drivers[i]->idProduct());
        driver_active[i] = true;

        const uint8_t *psz = drivers[i]->manufacturer();
        if (psz && *psz) Serial.printf("  manufacturer: %s\n", psz);
        psz = drivers[i]->product();
        if (psz && *psz) Serial.printf("  product: %s\n", psz);
        psz = drivers[i]->serialNumber();
        if (psz && *psz) Serial.printf("  Serial: %s\n", psz);
      }
    }
  }

  for (uint8_t i = 0; i < CNT_HIDDEVICES; i++) {
    if (*hiddrivers[i] != hid_driver_active[i]) {
      if (hid_driver_active[i]) {
        Serial.printf("*** HID Device %s - disconnected ***\n", hid_driver_names[i]);
        hid_driver_active[i] = false;
      } else {
        Serial.printf("*** HID Device %s %x:%x - connected ***\n", hid_driver_names[i], hiddrivers[i]->idVendor(), hiddrivers[i]->idProduct());
        hid_driver_active[i] = true;

        const uint8_t *psz = hiddrivers[i]->manufacturer();
        if (psz && *psz) Serial.printf("  manufacturer: %s\n", psz);
        psz = hiddrivers[i]->product();
        if (psz && *psz) Serial.printf("  product: %s\n", psz);
        psz = hiddrivers[i]->serialNumber();
        if (psz && *psz) Serial.printf("  Serial: %s\n", psz);
      }
    }
  }
}
