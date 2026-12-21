#include "battery.h"

#include <Arduino.h>

namespace battery {

Reading read() {
  analogReadResolution(12);
  uint32_t sum = 0;
  for (uint8_t i = 0; i < 16; i++) sum += analogReadVDDHDIV5();
  // A fifth of the voltage, against 3.6 V full scale.
  return Reading{(uint16_t)(sum * 3600 * 5 / (16 * 4096)), (NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk) != 0};
}

}  // namespace battery
