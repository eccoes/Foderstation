#pragma once
// Det som bara finns på det riktiga styrkortet. Styrlogiken i foderlogik.h vet inget om ESP32.
#include "foderlogik.h"
#include <cstdlib>
#ifdef USE_ESP32
#include <esp_system.h>
#endif

namespace foder {
inline Orsak omstartsorsak() {
#ifdef USE_ESP32
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return O_STROM;
    case ESP_RST_SW: return O_PROGRAM;
    case ESP_RST_PANIC: return O_KRASCH;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return O_WATCHDOG;
    case ESP_RST_BROWNOUT: return O_UNDERSPANNING;
    case ESP_RST_USB: return O_USB;
    default: return O_OKAND;
  }
#else
  // Integrationstesterna talar om varför programmet startades om.
  const char *o = getenv("FODER_OMSTART");
  return o ? static_cast<Orsak>(atoi(o)) : O_STROM;
#endif
}
}  // namespace foder
