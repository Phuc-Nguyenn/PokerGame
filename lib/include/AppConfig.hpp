#pragma once

#include "GameConfig.hpp"
#include "PlayerRegistry.hpp"

#include <vector>

namespace poker::config {

struct AppConfig {
  GameConfig game{};
  std::vector<PlayerConfig> players{};
};

}
