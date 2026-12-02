#include "PlayerStub.hpp"
#include "PlayerBase.hpp"
#include <tracy/Tracy.hpp>

namespace poker {

PlayerStub::PlayerStub(const config::GameConfig &gameConfig, config::StubPlayerConfig config)
    : PlayerBase(config.name, gameConfig), config_(std::move(config)) {}

std::expected<common::Action, errors::AppError> PlayerStub::PromptNextAction(common::RoundState /*state*/) {
  ZoneScoped;
  return common::Action{.command = common::Command::CheckCall, .amount = 0};
}

std::expected<void, errors::AppError> PlayerStub::Connect(boost::asio::any_io_executor /*executor*/) { return {}; }

} // namespace poker
