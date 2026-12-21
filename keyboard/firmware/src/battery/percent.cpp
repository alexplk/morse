#include "battery.h"

namespace battery {

uint8_t percent(uint16_t mv) {
  static const struct { uint16_t mv; uint8_t percent; } CURVE[] = {
    {3000, 0},  {3450, 5},  {3680, 10}, {3740, 20}, {3770, 30},  {3790, 40},
    {3820, 50}, {3870, 60}, {3920, 70}, {3980, 80}, {4060, 90}, {4200, 100},
  };
  if (mv <= CURVE[0].mv) return 0;
  for (uint8_t i = 1; i < sizeof(CURVE) / sizeof(CURVE[0]); i++) {
    const auto &a = CURVE[i - 1], &b = CURVE[i];
    if (mv < b.mv) return (uint8_t)(a.percent + (mv - a.mv) * (b.percent - a.percent) / (b.mv - a.mv));
  }
  return 100;
}

}  // namespace battery
