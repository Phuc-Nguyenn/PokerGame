#pragma once

#include "Common.hpp"
#include "Error.hpp"
#include "GameConfig.hpp"
#include "PlayerBase.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <expected>
#include <format>
#include <functional>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace poker::detail {

template <typename ConfigType>
concept IsValidPlayerConfig = requires(const ConfigType config, const nlohmann::json &json) {
  { config.name } -> std::convertible_to<std::string_view>;
  { ConfigType::FromJson(json) } -> std::same_as<std::expected<ConfigType, errors::AppError>>;
};

template <typename PlayerType>
concept IsValidPlayer = std::derived_from<PlayerType, PlayerBase> &&
                        requires {
                          typename PlayerType::Config;
                          { PlayerType::type() } -> std::convertible_to<std::string_view>;
                        } &&
                        IsValidPlayerConfig<typename PlayerType::Config> &&
                        std::constructible_from<PlayerType, const config::GameConfig &, typename PlayerType::Config>;

template <IsValidPlayer... PlayerTypes>
struct PlayerRegistryImpl {
public:
  using ConfigVariant = std::variant<typename PlayerTypes::Config...>;

  static_assert(sizeof...(PlayerTypes) > 0, "PlayerRegistry requires at least one player type");

  static consteval bool HasUniqueTypes() {
    std::array<std::string_view, sizeof...(PlayerTypes)> registeredTypes{PlayerTypes::type()...};
    std::ranges::sort(registeredTypes);
    return std::ranges::adjacent_find(registeredTypes) == registeredTypes.end();
  }

  static_assert(HasUniqueTypes(), "Registered player types must have unique type() keys");

  static std::expected<ConfigVariant, errors::AppError> FromJson(const nlohmann::json &json, const std::string_view scope = "players") {
    const auto playerType = config::GetConfigField<std::string>(json, "type", scope);
    if (!playerType) {
      return std::unexpected(playerType.error());
    }

    static const auto parsers = MakeParserTable();
    const auto matchingEntry = std::ranges::find(parsers, *playerType, &ParserEntry::type);
    if (matchingEntry == parsers.end()) {
      return std::unexpected(
          errors::AppError(errors::ConfigError::InvalidConfig, std::format("unknown player type=[{}] scope=[{}]", *playerType, scope)));
    }
    return matchingEntry->parse(json, scope);
  }

  static std::unique_ptr<PlayerBase> CreatePlayer(const config::GameConfig &gameConfig, ConfigVariant playerConfig) {
    static const auto playerFactories = MakeFactoryTable();
    return playerFactories.at(playerConfig.index())(gameConfig, std::move(playerConfig));
  }

private:
  using ParseFn = std::function<std::expected<ConfigVariant, errors::AppError>(const nlohmann::json &, std::string_view)>;
  using FactoryFn = std::function<std::unique_ptr<PlayerBase>(const config::GameConfig &, ConfigVariant &&)>;

  struct ParserEntry {
    std::string_view type{};
    ParseFn parse{};
  };

  template<typename PlayerType>
  static std::expected<ConfigVariant, errors::AppError> ParseConfig(const nlohmann::json &playerJson, const std::string_view scope) {
    using ConfigType = PlayerType::Config;

    const auto toVariant = [](ConfigType config) { return ConfigVariant{std::move(config)}; };
    if constexpr (requires { ConfigType::FromJson(playerJson, scope); }) {
      return ConfigType::FromJson(playerJson, scope).transform(toVariant);
    } else {
      return ConfigType::FromJson(playerJson).transform(toVariant);
    }
  }

  static std::array<ParserEntry, sizeof...(PlayerTypes)> MakeParserTable() {
    return std::array<ParserEntry, sizeof...(PlayerTypes)>{ParserEntry{.type = PlayerTypes::type(), .parse = &ParseConfig<PlayerTypes>}...};
  }

  template <typename PlayerType>
  static std::unique_ptr<PlayerBase> CreatePlayerFor(const config::GameConfig &gameConfig, ConfigVariant &&playerConfig) {
    return std::make_unique<PlayerType>(gameConfig, std::move(std::get<typename PlayerType::Config>(playerConfig)));
  }

  static std::array<FactoryFn, sizeof...(PlayerTypes)> MakeFactoryTable() {
    return std::array<FactoryFn, sizeof...(PlayerTypes)>{&CreatePlayerFor<PlayerTypes>...};
  }
};

}
