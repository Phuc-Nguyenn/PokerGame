#pragma once

#include "Card.hpp"
#include "Constants.hpp"
#include "Error.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <expected>
#include <format>
#include <nlohmann/json.hpp>
#include <ostream>
#include <span>
#include <string_view>
#include <vector>

namespace poker {
namespace common {

using TMoney = std::double_t;

enum class Command : std::uint8_t { Fold, CheckCall, Raise };

std::ostream &operator<<(std::ostream &output, Command command);

struct Action {
  Command command{Command::Fold};
  TMoney amount{0};
};

std::ostream &operator<<(std::ostream &output, Action action);

enum class Stage : std::uint8_t {
  Init,
  PreDeal,
  PreFlop,
  Flop,
  Turn,
  River,
  ShowDown,
  StopPlay,
  NumberOfStages,
};

std::ostream &operator<<(std::ostream &output, Stage stage);

struct RoundState {
  Stage stage{Stage::Init};
  TMoney pot{0};
  std::array<Card, constants::communityCardCount> communityCards{};
  std::uint8_t communityCardCount{0};
  std::vector<Action> prevActions{};
  TMoney lastRaiseTo{0};

  std::span<const Card> CommunityCards() const { return {communityCards.data(), communityCardCount}; }
  void AddCommunityCard(Card card);
  void AdvanceStage();
  void Reset();
};

}

namespace config {

template <typename FieldType>
std::expected<FieldType, errors::AppError> GetConfigField(const nlohmann::json &json, const std::string_view key,
                                                          const std::string_view scope = {}) {
  if (!json.is_object()) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::InvalidConfig, std::format("configuration is not a json object. scope=[{}]", scope)));
  }

  if (!json.contains(key)) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::MissingField, std::format("configuration is missing key=[{}]. scope=[{}]", key, scope)));
  }

  try {
    return json.at(key).get<FieldType>();
  } catch (const nlohmann::json::type_error &error) {
    return std::unexpected(errors::AppError(
        errors::ConfigError::InvalidFieldType,
        std::format("configuration has invalid field type for key=[{}]. scope=[{}] error=[{}]", key, scope, error.what())));
  } catch (const std::exception &error) {
    return std::unexpected(errors::AppError(
        errors::ConfigError::InvalidConfig,
        std::format("configuration read failed for key=[{}]. scope=[{}] error=[{}]", key, scope, error.what())));
  }
}

}
}
