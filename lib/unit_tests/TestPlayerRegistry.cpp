#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <variant>

#include "Error.hpp"
#include "GameConfig.hpp"
#include "HttpPlayer.hpp"
#include "PlayerRegistry.hpp"
#include "PlayerStub.hpp"

TEST(TestPlayerRegistry, ParsesAndCreatesHttpPlayerFromJson) {
  const nlohmann::json playerJson = {
      {"type", "http"},
      {"name", "alice"},
      {"hostname", "127.0.0.1"},
      {"port", 8080},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_TRUE(parsedResult.has_value());
  ASSERT_TRUE(std::holds_alternative<poker::HttpPlayer::Config>(*parsedResult));

  const auto &httpConfig = std::get<poker::HttpPlayer::Config>(*parsedResult);
  ASSERT_EQ(httpConfig.name, "alice");
  ASSERT_EQ(httpConfig.hostname, "127.0.0.1");
  ASSERT_EQ(httpConfig.port, 8080);

  const poker::config::GameConfig gameConfig{.initialMoney = 5000};
  const auto createdPlayer = poker::PlayerRegistry::CreatePlayer(gameConfig, *parsedResult);
  ASSERT_NE(createdPlayer, nullptr);
  ASSERT_NE(dynamic_cast<const poker::HttpPlayer *>(createdPlayer.get()), nullptr);
  ASSERT_EQ(createdPlayer->GetMoney(), gameConfig.initialMoney);
}

TEST(TestPlayerRegistry, ParsesAndCreatesStubPlayerFromJson) {
  const nlohmann::json playerJson = {
      {"type", "stub"},
      {"name", "bob"},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_TRUE(parsedResult.has_value());
  ASSERT_TRUE(std::holds_alternative<poker::PlayerStub::Config>(*parsedResult));

  const auto &stubConfig = std::get<poker::PlayerStub::Config>(*parsedResult);
  ASSERT_EQ(stubConfig.name, "bob");

  const poker::config::GameConfig gameConfig{.initialMoney = 2500};
  const auto createdPlayer = poker::PlayerRegistry::CreatePlayer(gameConfig, *parsedResult);
  ASSERT_NE(createdPlayer, nullptr);
  ASSERT_NE(dynamic_cast<const poker::PlayerStub *>(createdPlayer.get()), nullptr);
  ASSERT_EQ(createdPlayer->GetMoney(), gameConfig.initialMoney);
}

TEST(TestPlayerRegistry, ReturnsMissingFieldWhenTypeIsMissing) {
  const nlohmann::json playerJson = {
      {"name", "bob"},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_FALSE(parsedResult.has_value());
  ASSERT_EQ(parsedResult.error().code, poker::errors::ConfigError::MissingField);
}

TEST(TestPlayerRegistry, ReturnsInvalidConfigWhenTypeIsUnknown) {
  const nlohmann::json playerJson = {
      {"type", "unknown"},
      {"name", "bob"},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_FALSE(parsedResult.has_value());
  ASSERT_EQ(parsedResult.error().code, poker::errors::ConfigError::InvalidConfig);
}

TEST(TestPlayerRegistry, ReturnsMissingFieldWhenHttpFieldsAreMissing) {
  const nlohmann::json playerJson = {
      {"type", "http"},
      {"name", "alice"},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_FALSE(parsedResult.has_value());
  ASSERT_EQ(parsedResult.error().code, poker::errors::ConfigError::MissingField);
}

TEST(TestPlayerRegistry, ReturnsInvalidFieldTypeWhenPortIsNotNumeric) {
  const nlohmann::json playerJson = {
      {"type", "http"},
      {"name", "alice"},
      {"hostname", "127.0.0.1"},
      {"port", "bad"},
  };

  const auto parsedResult = poker::PlayerRegistry::FromJson(playerJson);
  ASSERT_FALSE(parsedResult.has_value());
  ASSERT_EQ(parsedResult.error().code, poker::errors::ConfigError::InvalidFieldType);
}
