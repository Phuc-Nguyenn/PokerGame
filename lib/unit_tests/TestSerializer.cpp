#include <gtest/gtest.h>

#include <cstddef>
#include <nlohmann/json.hpp>
#include <span>
#include <string_view>
#include <vector>

#include "Card.hpp"
#include "Common.hpp"
#include "Error.hpp"
#include "Serializer.hpp"

namespace {

std::vector<std::byte> ToBytes(const std::string_view text) {
  const auto *bytePtr = reinterpret_cast<const std::byte *>(text.data());
  return std::vector<std::byte>(bytePtr, bytePtr + text.size());
}

}

TEST(TestSerializer, SerializesEmptyRoundStateWithEmptyArrays) {
  const poker::serializer::json::JsonSerializer serializer;
  const poker::common::RoundState state{};

  const auto serialized = serializer.Serialize(state);
  ASSERT_TRUE(serialized.has_value());

  const nlohmann::json parsed = nlohmann::json::parse(*serialized);
  ASSERT_TRUE(parsed.contains("board"));
  ASSERT_TRUE(parsed.contains("history"));
  ASSERT_TRUE(parsed.at("board").is_array());
  ASSERT_TRUE(parsed.at("history").is_array());
  ASSERT_TRUE(parsed.at("board").empty());
  ASSERT_TRUE(parsed.at("history").empty());
}

TEST(TestSerializer, SerializesPopulatedRoundState) {
  const poker::serializer::json::JsonSerializer serializer;
  poker::common::RoundState state{};
  state.AddCommunityCard(poker::Card{poker::Suit::Spades, poker::Rank::Ace});
  state.AddCommunityCard(poker::Card{poker::Suit::Hearts, poker::Rank::Ten});
  state.prevActions.push_back(poker::common::Action{.command = poker::common::Command::CheckCall, .amount = 0});
  state.prevActions.push_back(poker::common::Action{.command = poker::common::Command::Raise, .amount = 25.5});
  state.prevActions.push_back(poker::common::Action{.command = poker::common::Command::Fold, .amount = 0});

  const auto serialized = serializer.Serialize(state);
  ASSERT_TRUE(serialized.has_value());

  const nlohmann::json parsed = nlohmann::json::parse(*serialized);
  ASSERT_EQ(parsed.at("board").size(), 2u);
  ASSERT_EQ(parsed.at("board").at(0), "A1");
  ASSERT_EQ(parsed.at("board").at(1), "T4");
  ASSERT_EQ(parsed.at("history").size(), 3u);
  ASSERT_EQ(parsed.at("history").at(0), "C");
  ASSERT_EQ(parsed.at("history").at(1), "R25.5");
  ASSERT_EQ(parsed.at("history").at(2), "F");
}

TEST(TestSerializer, DeserializesValidActions) {
  const poker::serializer::json::JsonSerializer serializer;

  const auto checkCallBytes = ToBytes(R"("C")");
  const auto checkCallResult = serializer.Deserialize(std::span<const std::byte>{checkCallBytes});
  ASSERT_TRUE(checkCallResult.has_value());
  ASSERT_EQ(checkCallResult->command, poker::common::Command::CheckCall);

  const auto foldBytes = ToBytes(R"("F")");
  const auto foldResult = serializer.Deserialize(std::span<const std::byte>{foldBytes});
  ASSERT_TRUE(foldResult.has_value());
  ASSERT_EQ(foldResult->command, poker::common::Command::Fold);

  const auto raiseBytes = ToBytes(R"("R42.5")");
  const auto raiseResult = serializer.Deserialize(std::span<const std::byte>{raiseBytes});
  ASSERT_TRUE(raiseResult.has_value());
  ASSERT_EQ(raiseResult->command, poker::common::Command::Raise);
  ASSERT_DOUBLE_EQ(raiseResult->amount, 42.5);

  const auto allInBytes = ToBytes(R"("A100")");
  const auto allInResult = serializer.Deserialize(std::span<const std::byte>{allInBytes});
  ASSERT_TRUE(allInResult.has_value());
  ASSERT_EQ(allInResult->command, poker::common::Command::Raise);
  ASSERT_DOUBLE_EQ(allInResult->amount, 100.0);
}

TEST(TestSerializer, ReturnsErrorsForInvalidPayloads) {
  const poker::serializer::json::JsonSerializer serializer;

  const auto invalidJsonBytes = ToBytes("{bad");
  const auto invalidJsonResult = serializer.Deserialize(std::span<const std::byte>{invalidJsonBytes});
  ASSERT_FALSE(invalidJsonResult.has_value());
  ASSERT_EQ(invalidJsonResult.error().code, poker::errors::ClientError::BadRequest);

  const auto nonStringBytes = ToBytes("123");
  const auto nonStringResult = serializer.Deserialize(std::span<const std::byte>{nonStringBytes});
  ASSERT_FALSE(nonStringResult.has_value());
  ASSERT_EQ(nonStringResult.error().code, poker::errors::ClientError::BadRequest);

  const auto emptyStringBytes = ToBytes(R"("")");
  const auto emptyStringResult = serializer.Deserialize(std::span<const std::byte>{emptyStringBytes});
  ASSERT_FALSE(emptyStringResult.has_value());
  ASSERT_EQ(emptyStringResult.error().code, poker::errors::ClientError::InvalidAction);

  const auto unknownCommandBytes = ToBytes(R"("X10")");
  const auto unknownCommandResult = serializer.Deserialize(std::span<const std::byte>{unknownCommandBytes});
  ASSERT_FALSE(unknownCommandResult.has_value());
  ASSERT_EQ(unknownCommandResult.error().code, poker::errors::ClientError::InvalidAction);

  const auto invalidAmountBytes = ToBytes(R"("Rabc")");
  const auto invalidAmountResult = serializer.Deserialize(std::span<const std::byte>{invalidAmountBytes});
  ASSERT_FALSE(invalidAmountResult.has_value());
  ASSERT_EQ(invalidAmountResult.error().code, poker::errors::ClientError::InvalidAction);
}
