#include "HttpPlayer.hpp"
#include "Common.hpp"
#include "Error.hpp"
#include "PlayerBase.hpp"
#include "contract.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <tracy/Tracy.hpp>
#include <utility>
#include <vector>

namespace poker {

std::expected<HttpPlayer::Config, errors::AppError> HttpPlayer::Config::FromJson(const nlohmann::json &json, const std::string_view scope) {
  auto parsedName = config::GetConfigField<std::string>(json, "name", scope);
  if (!parsedName) {
    return std::unexpected(parsedName.error());
  }

  const auto playerScope = std::format("player={}", *parsedName);
  auto parsedHostname = config::GetConfigField<std::string>(json, "hostname", playerScope);
  if (!parsedHostname) {
    return std::unexpected(parsedHostname.error());
  }

  const auto parsedPort = config::GetConfigField<std::uint16_t>(json, "port", playerScope);
  if (!parsedPort) {
    return std::unexpected(parsedPort.error());
  }

  return Config{
      .name = std::move(*parsedName),
      .hostname = std::move(*parsedHostname),
      .port = *parsedPort,
  };
}

HttpPlayer::HttpPlayer(const config::GameConfig &gameConfig, Config config)
    : PlayerBase(config.name, gameConfig), config_(std::move(config)) {}

std::expected<common::Action, errors::AppError> HttpPlayer::PromptNextAction(const common::RoundState &state) {
  ZoneScoped;
  PRECOND(connection_ != nullptr, std::format("connection={}", static_cast<const void *>(connection_.get())));

  const auto addPlayerContext = [this](errors::AppError error) {
    error.context = std::format("player_id=[{}] {}", GetPlayerId(), error.context);
    return error;
  };

  return serializer_.Serialize(state)
      .and_then([this](const std::vector<std::byte> &bytes) { return connection_->SendRecv(bytes, "/next_move"); })
      .and_then([this](const std::vector<std::byte> &response) { return serializer_.Deserialize(response); })
      .transform_error(addPlayerContext);
}

std::expected<void, errors::AppError> HttpPlayer::Connect(boost::asio::any_io_executor executor) {
  if (connection_) {
    return std::unexpected(
        errors::AppError(errors::ConnectionError::AlreadyConnected,
                         std::format("player is already connected. player_id=[{}] host=[{}] port=[{}]", GetPlayerId(), config_.hostname,
                                     config_.port)));
  }

  connection_ = std::make_unique<Connection>(std::move(executor), config_.hostname, config_.port);
  return {};
}

}
