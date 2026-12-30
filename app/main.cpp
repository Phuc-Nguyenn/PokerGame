#include "PokerGame.hpp"

#include <boost/filesystem.hpp>
#include <spdlog/spdlog.h>
#include <string>

int main(const int argc, char **argv) {
  spdlog::set_pattern("[%H:%M:%S %z] [%^-%l-%$] [%s:%#]\t\t%v");

  constexpr bool isDebugLogActive = SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_DEBUG;
  if constexpr (isDebugLogActive) {
    spdlog::set_level(spdlog::level::debug);
  }

  const boost::filesystem::path configPath =
      argc == 1 ? boost::filesystem::current_path() / std::string("configs.json") : boost::filesystem::path(std::string(argv[1]));

  poker::PokerGame pokerGame{};
  const auto result = pokerGame.Init(configPath).and_then([&] { return pokerGame.Start(); });

  if (!result) {
    const auto &error = result.error();
    SPDLOG_CRITICAL("poker_game_failed error=[{}]", error.what());
    return 1;
  }

  return 0;
}
