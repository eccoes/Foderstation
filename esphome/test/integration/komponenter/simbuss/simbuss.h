#pragma once
#include "esphome/components/i2c/i2c_bus.h"
#include "esphome/core/component.h"

namespace esphome::simbuss {

// Varje överföring skickas över ett unix-uttag: adress, antal att skriva, antal att läsa, data.
// Svaret är en felkod följd av det som lästes.
class SimBuss : public i2c::I2CBus, public Component {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
  i2c::ErrorCode write_readv(uint8_t adress, const uint8_t *ut, size_t antal_ut, uint8_t *in, size_t antal_in) override;

 protected:
  int fd_{-1};
};

}  // namespace esphome::simbuss
