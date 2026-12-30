#pragma once

#include "Connection.hpp"
#include "PlayerBase.hpp"
#include "Serializer.hpp"

#include <boost/asio/any_io_executor.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace poker {

class HttpPlayer : public PlayerBase {
public:
  static constexpr std::string_view type() { return "http"; }

  struct Config {
    std::string name{};
    std::string hostname{};
    std::uint16_t port{};

    static std::expected<Config, errors::AppError> FromJson(const nlohmann::json &json, std::string_view scope = "players");
  };

  HttpPlayer(const config::GameConfig &gameConfig, Config config);

  std::expected<common::Action, errors::AppError> PromptNextAction(const common::RoundState &state) override;

  std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) override;

private:
  std::unique_ptr<Connection> connection_;
  serializer::json::JsonSerializer serializer_;
  Config config_;
};

}
