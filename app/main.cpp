
#include "Common.hpp"
#include "PokerGame.hpp"

#include <boost/filesystem.hpp>
#include <spdlog/spdlog.h>

int main(int argc, char **argv) {
  spdlog::set_pattern("[%H:%M:%S %z] [%^-%l-%$] [%s:%#]\t\t%v");

#ifndef NDEBUG
  spdlog::set_level(spdlog::level::debug);
#endif

  boost::filesystem::path configPath;
  if (argc == 1) {
    configPath = boost::filesystem::current_path() / std::string("configs.json");
  } else {
    std::string configFilename = argv[1];
    configPath = boost::filesystem::current_path() / configFilename;
  }

  poker::PokerGame sim{};
  auto result = sim.Init(configPath).and_then([&]() { return sim.Start(); });

  if (!result) {
    const auto &err = result.error();
    SPDLOG_CRITICAL("Poker game failed. {}", err.what());
  }

  return 0;
}