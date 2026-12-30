#include "PlayerStub.hpp"
#include "Common.hpp"
#include "PlayerBase.hpp"

#include <string>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker {

std::expected<PlayerStub::Config, errors::AppError> PlayerStub::Config::FromJson(const nlohmann::json &json, const std::string_view scope) {
  return config::GetConfigField<std::string>(json, "name", scope).transform([](std::string parsedName) { return Config{.name = std::move(parsedName)}; });
}

PlayerStub::PlayerStub(const config::GameConfig &gameConfig, Config config)
    : PlayerBase(config.name, gameConfig), config_(std::move(config)) {}

std::expected<common::Action, errors::AppError> PlayerStub::PromptNextAction([[maybe_unused]] const common::RoundState &state) {
  ZoneScoped;
  return common::Action{.command = common::Command::CheckCall, .amount = 0};
}

std::expected<void, errors::AppError> PlayerStub::Connect([[maybe_unused]] boost::asio::any_io_executor executor) { return {}; }

}
