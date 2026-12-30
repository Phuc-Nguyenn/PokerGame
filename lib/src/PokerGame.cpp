#include "PokerGame.hpp"
#include "Error.hpp"
#include "Evaluator/EvaluatorDpHash.hpp"
#include "GameConfig.hpp"
#include "HttpPlayer.hpp"
#include "PlayerBase.hpp"
#include "PlayerStub.hpp"

#include <boost/filesystem.hpp>
#include <boost/filesystem/path.hpp>
#include <cerrno>
#include <cstddef>
#include <expected>
#include <format>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>
#include <variant>

namespace poker {

PokerGame::PokerGame() : engine_(players_, config_) {}

using config::AppConfig;
using config::GameConfig;
using config::GetConfigField;
using config::HttpPlayerConfig;
using config::PlayerConfig;
using config::PlayerConfigs;
using config::StubPlayerConfig;

namespace {

template <class... Ts> struct Overloaded : Ts... {
  using Ts::operator()...;
};

} // namespace

std::expected<AppConfig, errors::AppError> PokerGame::ReadConfig(const boost::filesystem::path &file) {
  std::ifstream f{file.string()};

  if (!f.is_open()) {
    int err = errno;
    std::error_code ec(err, std::generic_category());
    return std::unexpected(errors::AppError(errors::ConfigError::FileOpenFailed,
                                            std::format("failed opening configuration file at path=[{}] error=[{}]", file.string(), ec.message())));
  }

  nlohmann::json json = nlohmann::json::parse(f, nullptr, false);
  if (json.is_discarded()) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::ParseError, std::format("failed parsing configuration file. path=[{}]", file.string())));
  }
  if (json.empty()) {
    return std::unexpected(errors::AppError(errors::ConfigError::EmptyConfig, std::format("configuration file is empty. path=[{}]", file.string())));
  }

  AppConfig cfg{};
  nlohmann::json::array_t player_configs;
  const std::string root_scope = std::format("path={}", file.string());

  return GetConfigField(json, "hostname", cfg.game.hostname, root_scope)
      .and_then([&] { return GetConfigField(json, "players", player_configs, root_scope); })
      .and_then([&] { return GetConfigField(json, "port", cfg.game.port, root_scope); })
      .and_then([&] { return GetConfigField(json, "bb", cfg.game.bb, root_scope); })
      .and_then([&] { return GetConfigField(json, "sb", cfg.game.sb, root_scope); })
      .and_then([&] { return GetConfigField(json, "initial_money", cfg.game.initial_money, root_scope); })
      .and_then([&]() -> std::expected<AppConfig, errors::AppError> {
        cfg.game.number_of_players = static_cast<int>(player_configs.size());
        cfg.players.reserve(player_configs.size());
        for (std::size_t i = 0; i < player_configs.size(); ++i) {
          auto new_player = PlayerConfigs::FromJson(player_configs[i], std::format("player index={}", i));
          if (!new_player) {
            return std::unexpected(new_player.error());
          }
          cfg.players.push_back(std::move(*new_player));
        }

        SPDLOG_INFO("config_loaded path=[{}] players=[{}]", file.string(), cfg.game.number_of_players);
        return cfg;
      });
}

std::expected<void, errors::AppError> PokerGame::Init(const boost::filesystem::path &file) {
  auto parsed = ReadConfig(file);
  if (!parsed.has_value()) {
    return std::unexpected(parsed.error());
  }

  SPDLOG_INFO("config_parsed path=[{}]", file.string());
  config_ = std::move(parsed->game);

  players_.reserve(parsed->players.size());
  for (auto &player_config : parsed->players) {
    players_.emplace_back(CreatePlayer(config_, std::move(player_config)));
  }

  if (auto result = ConnectPlayers(); !result.has_value()) {
    return std::unexpected(result.error());
  }

  return {};
}

std::expected<void, errors::AppError> PokerGame::ConnectPlayers() {
  return ForEachPlayer(players_, [this](PlayerBase &player) -> std::expected<void, errors::AppError> { return player.Connect(ctx_.get_executor()); });
}

std::expected<void, errors::AppError> PokerGame::Start() { return engine_.Start(); }

std::expected<void, errors::AppError> PokerGame::Stop() { return {}; }

std::unique_ptr<PlayerBase> PokerGame::CreatePlayer(const GameConfig &gameConfig, PlayerConfig config) {
  return std::visit(
      Overloaded{
          [&gameConfig](HttpPlayerConfig &&c) -> std::unique_ptr<PlayerBase> { return std::make_unique<HttpPlayer>(gameConfig, std::move(c)); },
          [&gameConfig](StubPlayerConfig &&c) -> std::unique_ptr<PlayerBase> { return std::make_unique<PlayerStub>(gameConfig, std::move(c)); },
      },
      std::move(config));
}

} // namespace poker
