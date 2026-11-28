#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "PlayerConfig.hpp"

namespace poker::config {

struct GameConfig {
  std::string hostname{};
  int port{};
  int number_of_players{};
  std::uint32_t bb{};
  std::uint32_t sb{};
  std::uint32_t initial_money{};
};

struct AppConfig {
  GameConfig game{};
  std::vector<PlayerConfig> players{};
};

} // namespace poker::config
