#pragma once

#include "Common.hpp"
#include "Error.hpp"

#include <concepts>
#include <expected>
#include <format>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace poker::config::detail {

template <typename TConfig>
concept IsValidConfig = requires(TConfig cfg, const nlohmann::json &json) {
  { cfg.name } -> std::convertible_to<std::string_view>;
  { cfg.FromJson(json) } -> std::same_as<std::expected<void, errors::AppError>>;
  { TConfig::type() } -> std::convertible_to<std::string_view>;
};

template <IsValidConfig... Ts> struct PlayerConfigRegistry {
public:
  using Variant = std::variant<Ts...>;

  static std::expected<Variant, errors::AppError> FromJson(const nlohmann::json &json, std::string_view scope = "players") {
    std::string player_type{};
    if (auto res = GetConfigField(json, "type", player_type, scope); !res) {
      return std::unexpected(res.error());
    }

    std::expected<Variant, errors::AppError> out =
        std::unexpected(errors::AppError(errors::ConfigError::InvalidConfig, std::format("unknown player type=[{}] scope=[{}]", player_type, scope)));

    (TryParse<Ts>(player_type, json, scope, out) || ...);
    return out;
  }

private:
  template <typename T>
  static bool TryParse(std::string_view player_type, const nlohmann::json &json, std::string_view scope,
                       std::expected<Variant, errors::AppError> &out) {
    if (T::type() != player_type) {
      return false;
    }

    T cfg{};
    if constexpr (requires { cfg.FromJson(json, scope); }) {
      out = cfg.FromJson(json, scope).transform([&] { return Variant{std::move(cfg)}; });
    } else {
      out = cfg.FromJson(json).transform([&] { return Variant{std::move(cfg)}; });
    }
    return true;
  }
};

} // namespace poker::config::detail