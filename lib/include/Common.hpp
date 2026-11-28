#pragma once
#include "Card.hpp"
#include "Error.hpp"

#include <cmath>
#include <cstdint>
#include <expected>
#include <nlohmann/json.hpp>
#include <ostream>
#include <vector>
namespace poker {
namespace common {

using TMoney = std::double_t;

enum class Command { Fold, CheckCall, Raise };

std::ostream &operator<<(std::ostream &o, Command c);
struct Action {
  Command command;
  TMoney amount;
};

std::ostream &operator<<(std::ostream &o, Action a);

enum class Stage {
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

std::ostream &operator<<(std::ostream &o, Stage s);

struct RoundState {
  common::Stage stage;
  common::TMoney pot;
  std::vector<Card> communityCards;
  std::vector<common::Action> prevActions;
  common::TMoney lastRaiseTo{0};

  void AdvanceStage();
  void Reset();
};

} // namespace common

namespace config {

template <typename T>
std::expected<void, errors::AppError> GetConfigField(const nlohmann::json &j, std::string_view key, T &out, std::string_view scope = {}) {
  if (!j.is_object()) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::InvalidConfig, std::format("configuration is not a json object. scope=[{}]", scope)));
  }

  if (!j.contains(key)) {
    return std::unexpected(
        errors::AppError(errors::ConfigError::MissingField, std::format("configuration is missing key=[{}]. scope=[{}]", key, scope)));
  }

  try {
    out = j.at(key).get<T>();
    return {};
  } catch (const nlohmann::json::type_error &e) {
    return std::unexpected(errors::AppError(errors::ConfigError::InvalidFieldType, std::format("configuration has invalid field type for "
                                                                                               "key=[{}]. scope=[{}] error=[{}]",
                                                                                               key, scope, e.what())));
  } catch (const std::exception &e) {
    return std::unexpected(errors::AppError(errors::ConfigError::InvalidConfig,
                                            std::format("configuration read failed for key=[{}]. scope=[{}] error=[{}]", key, scope, e.what())));
  }
}
} // namespace config

} // namespace poker