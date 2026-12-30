#include "PokerGame.hpp"
#include "AppConfig.hpp"
#include "Error.hpp"
#include "PlayerBase.hpp"
#include "PlayerRegistry.hpp"

#include <algorithm>
#include <boost/filesystem.hpp>
#include <boost/filesystem/path.hpp>
#include <cerrno>
#include <cstdint>
#include <expected>
#include <format>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <ranges>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>

namespace poker {

PokerGame::PokerGame() : engine_(players_, config_) {}

using config::AppConfig;
using config::GetConfigField;

std::expected<AppConfig, errors::AppError> PokerGame::ReadConfig(const boost::filesystem::path &configFile) {
  std::ifstream configStream{configFile.string()};

  if (!configStream.is_open()) {
    const int errorNumber = errno;
    const std::error_code errorCode(errorNumber, std::generic_category());
    return std::unexpected(
        errors::AppError(errors::ConfigError::FileOpenFailed,
                         std::format("failed opening configuration file at path=[{}] error=[{}]", configFile.string(), errorCode.message())));
  }

  const nlohmann::json json = nlohmann::json::parse(configStream, nullptr, false);
  if (json.is_discarded()) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::ParseError, std::format("failed parsing configuration file. path=[{}]", configFile.string())));
  }
  if (json.empty()) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::EmptyConfig, std::format("configuration file is empty. path=[{}]", configFile.string())));
  }

  const std::string rootScope = std::format("path={}", configFile.string());

  auto hostname = GetConfigField<std::string>(json, "hostname", rootScope);
  if (!hostname) {
    return std::unexpected(hostname.error());
  }

  const auto playerConfigs = GetConfigField<nlohmann::json::array_t>(json, "players", rootScope);
  if (!playerConfigs) {
    return std::unexpected(playerConfigs.error());
  }

  const auto port = GetConfigField<std::uint16_t>(json, "port", rootScope);
  if (!port) {
    return std::unexpected(port.error());
  }

  const auto bigBlind = GetConfigField<std::uint32_t>(json, "bb", rootScope);
  if (!bigBlind) {
    return std::unexpected(bigBlind.error());
  }

  const auto smallBlind = GetConfigField<std::uint32_t>(json, "sb", rootScope);
  if (!smallBlind) {
    return std::unexpected(smallBlind.error());
  }

  const auto initialMoney = GetConfigField<std::uint32_t>(json, "initial_money", rootScope);
  if (!initialMoney) {
    return std::unexpected(initialMoney.error());
  }

  AppConfig appConfig{
      .game =
          config::GameConfig{
              .hostname = std::move(*hostname),
              .port = *port,
              .numberOfPlayers = static_cast<std::uint8_t>(playerConfigs->size()),
              .bigBlind = *bigBlind,
              .smallBlind = *smallBlind,
              .initialMoney = *initialMoney,
          },
      .players = {},
  };

  appConfig.players.reserve(playerConfigs->size());
  for (const auto [playerCfgIndex, playerJson] : std::views::enumerate(*playerConfigs)) {
    auto parsedPlayer = PlayerRegistry::FromJson(playerJson, std::format("player index={}", playerCfgIndex));
    if (!parsedPlayer) {
      return std::unexpected(parsedPlayer.error());
    }
    appConfig.players.push_back(std::move(*parsedPlayer));
  }

  SPDLOG_INFO("config_loaded path={} players={}", configFile.string(), appConfig.game.numberOfPlayers);
  return appConfig;
}

std::expected<void, errors::AppError> PokerGame::Init(const boost::filesystem::path &configFile) {
  auto parsed = ReadConfig(configFile);
  if (!parsed.has_value()) {
    return std::unexpected(parsed.error());
  }

  SPDLOG_INFO("config_parsed path={}", configFile.string());
  config_ = std::move(parsed->game);

  const auto createPlayer = [this](config::PlayerConfig &playerConfig) {
    return PlayerRegistry::CreatePlayer(config_, std::move(playerConfig));
  };
  players_.reserve(parsed->players.size());
  std::ranges::transform(parsed->players, std::back_inserter(players_), createPlayer);

  if (const auto result = ConnectPlayers(); !result.has_value()) {
    return std::unexpected(result.error());
  }

  return {};
}

std::expected<void, errors::AppError> PokerGame::ConnectPlayers() {
  const auto connectPlayer = [this](PlayerBase &player) -> std::expected<void, errors::AppError> {
    return player.Connect(ioContext_.get_executor());
  };
  return ForEachPlayer(players_, connectPlayer);
}

std::expected<void, errors::AppError> PokerGame::Start() { return engine_.Start(); }

void PokerGame::Stop() {}

}
