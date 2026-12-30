#pragma once

#include "PlayerBase.hpp"

#include <boost/asio/any_io_executor.hpp>
#include <expected>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace poker {

class PlayerStub : public PlayerBase {
public:
  static constexpr std::string_view type() { return "stub"; }

  struct Config {
    std::string name{"stub"};

    static std::expected<Config, errors::AppError> FromJson(const nlohmann::json &json, std::string_view scope = "players");
  };

  PlayerStub(const config::GameConfig &gameConfig, Config config);

  std::expected<common::Action, errors::AppError> PromptNextAction(const common::RoundState &state) override;

  std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) override;

private:
  Config config_{};
};

}
