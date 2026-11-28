#pragma once

#include "Common.hpp"
#include "Error.hpp"
#include "detail/PlayerConfigDetail.hpp"

#include <cstdint>
#include <expected>
#include <format>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace poker::config {

struct HttpPlayerConfig {
  static constexpr std::string_view type() { return "http"; }
  
  std::string name{};
  std::string hostname{};
  std::uint16_t port{};

  std::expected<void, errors::AppError> FromJson(const nlohmann::json &json, std::string_view scope = "players") {
    return GetConfigField(json, "name", name, scope)
        .and_then([&] { return GetConfigField(json, "hostname", hostname, std::format("player={}", name)); })
        .and_then([&] { return GetConfigField(json, "port", port, std::format("player={}", name)); });
  }
};

struct StubPlayerConfig {
  static constexpr std::string_view type() { return "stub"; }
  
  std::string name{"stub"};

  std::expected<void, errors::AppError> FromJson(const nlohmann::json &json, std::string_view scope = "players") {
    return GetConfigField(json, "name", name, scope);
  }
};

// ----------------------------------------------------------------------------------------------------------------------------------------------------
// Register a New Player's Config:

using PlayerConfigs = detail::PlayerConfigRegistry<HttpPlayerConfig, StubPlayerConfig>;
using PlayerConfig = PlayerConfigs::Variant;

// ----------------------------------------------------------------------------------------------------------------------------------------------------

} // namespace poker::config
