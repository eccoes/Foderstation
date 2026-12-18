#include "simbuss.h"

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>

#include "esphome/components/api/api_server.h"
#include "esphome/core/log.h"

namespace esphome::simbuss {

void SimBuss::setup() {
  // Egen port, så att flera tester kan köras samtidigt.
  if (const char *port = getenv("FODER_PORT"))
    api::global_api_server->set_port(atoi(port));
  sockaddr_un a{};
  a.sun_family = AF_UNIX;
  const char *uttag = getenv("FODER_UTTAG");
  strncpy(a.sun_path, uttag ? uttag : "", sizeof(a.sun_path) - 1);
  this->fd_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
  if (::connect(this->fd_, reinterpret_cast<sockaddr *>(&a), sizeof(a)) != 0) {
    ESP_LOGE("simbuss", "Hittar inte det simulerade kortet");
    _exit(1);
  }
}

i2c::ErrorCode SimBuss::write_readv(uint8_t adress, const uint8_t *ut, size_t antal_ut, uint8_t *in, size_t antal_in) {
  uint8_t b[64] = {adress, static_cast<uint8_t>(antal_ut), static_cast<uint8_t>(antal_in)};
  if (antal_ut > sizeof(b) - 3 || antal_in > sizeof(b) - 1)
    return i2c::ERROR_TOO_LARGE;
  if (antal_ut)
    memcpy(b + 3, ut, antal_ut);
  if (::send(this->fd_, b, 3 + antal_ut, MSG_NOSIGNAL) < 0)
    _exit(0);  // testet är slut
  if (::recv(this->fd_, b, 1 + antal_in, MSG_WAITALL) != static_cast<ssize_t>(1 + antal_in))
    _exit(0);
  if (b[0] == 0 && antal_in)
    memcpy(in, b + 1, antal_in);
  return static_cast<i2c::ErrorCode>(b[0]);
}

}  // namespace esphome::simbuss
