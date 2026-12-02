#include "HttpPlayer.hpp"
#include "Error.hpp"
#include "PlayerBase.hpp"
#include "contract.hpp"
#include <format>
#include <tracy/Tracy.hpp>

namespace poker {

HttpPlayer::HttpPlayer(const config::GameConfig &gameConfig, config::HttpPlayerConfig config)
    : PlayerBase(config.name, gameConfig), config_(std::move(config)) {}

std::expected<common::Action, errors::AppError> HttpPlayer::PromptNextAction(common::RoundState state) {
  ZoneScoped;
  PRECOND(connection_ != nullptr, std::format("connection={}", static_cast<const void *>(connection_.get())));

  auto bytes = serializer_.Serialize(state);

  auto result = connection_->SendRecv(bytes, "/next_move");
  if (!result.has_value()) {
    return std::unexpected(result.error());
  }

  auto action = serializer_.Deserialize(*result);
  if (!action) {
    return std::unexpected(
        errors::AppError(errors::ClientError::InvalidAction, std::format("failed to deserialize player action. player id=[{}]", GetPlayerId())));
  }

  return action.value();
}

std::expected<void, errors::AppError> HttpPlayer::Connect(boost::asio::any_io_executor executor) {
  if (connection_) {
    return std::unexpected(
        errors::AppError(errors::ConnectionError::AlreadyConnected, std::format("player is already connected. player id=[{}] host=[{}] port=[{}]",
                                                                                GetPlayerId(), config_.hostname, config_.port)));
  }

  connection_ = std::make_unique<Connection>(executor, config_.hostname, config_.port);

  if (!connection_) {
    return std::unexpected(errors::AppError(errors::ConnectionError::ConnectFailed, std::format("failed to create player connection. player id=[{}] "
                                                                                                "host=[{}] port=[{}]",
                                                                                                GetPlayerId(), config_.hostname, config_.port)));
  }

  return {};
}

} // namespace poker
