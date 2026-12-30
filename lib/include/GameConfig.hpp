#pragma once

#include <cstdint>
#include <string>

namespace poker::config {

struct GameConfig {
  std::string hostname{};
  std::uint16_t port{};
  std::uint8_t numberOfPlayers{};
  std::uint32_t bigBlind{};
  std::uint32_t smallBlind{};
  std::uint32_t initialMoney{};
};

}
