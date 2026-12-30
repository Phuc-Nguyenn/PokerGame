#include "Serializer.hpp"

#include <charconv>
#include <format>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <string_view>
#include <system_error>
#include <tracy/Tracy.hpp>

namespace poker::serializer::json {

std::expected<std::string, errors::AppError> Serialize(const common::Action action) {
  switch (action.command) {
  case common::Command::Fold:
    return std::string{"F"};
  case common::Command::CheckCall:
    return std::string{"C"};
  case common::Command::Raise:
    return std::format("R{}", action.amount);
  }
  SPDLOG_ERROR("action_serialize_failed command={}", static_cast<int>(action.command));
  return std::unexpected(
      errors::AppError(errors::SimError::SerializationFailed, std::format("unknown action command=[{}]", static_cast<int>(action.command))));
}

std::expected<std::string, errors::AppError> Serialize(const Suit suit) {
  switch (suit) {
  case Suit::Spades:
    return std::string{"1"};
  case Suit::Clubs:
    return std::string{"2"};
  case Suit::Diamond:
    return std::string{"3"};
  case Suit::Hearts:
    return std::string{"4"};
  case Suit::Unassigned:
    return std::string{"Unassigned"};
  }
  SPDLOG_ERROR("suit_serialize_failed suit={}", static_cast<int>(suit));
  return std::unexpected(errors::AppError(errors::SimError::SerializationFailed, std::format("unknown suit=[{}]", static_cast<int>(suit))));
}

std::expected<char, errors::AppError> Serialize(const Rank rank) {
  switch (rank) {
  case Rank::Ace:
    return 'A';
  case Rank::Ten:
    return 'T';
  case Rank::Jack:
    return 'J';
  case Rank::Queen:
    return 'Q';
  case Rank::King:
    return 'K';
  case Rank::Two:
  case Rank::Three:
  case Rank::Four:
  case Rank::Five:
  case Rank::Six:
  case Rank::Seven:
  case Rank::Eight:
  case Rank::Nine:
    return static_cast<char>('0' + static_cast<int>(rank));
  case Rank::Unassigned:
    break;
  }
  SPDLOG_ERROR("rank_serialize_failed rank={}", static_cast<int>(rank));
  return std::unexpected(errors::AppError(errors::SimError::SerializationFailed, std::format("invalid rank=[{}]", static_cast<int>(rank))));
}

std::expected<std::string, errors::AppError> Serialize(const Card card) {
  const auto rank = Serialize(card.rank);
  if (!rank) {
    return std::unexpected(rank.error());
  }
  const auto suit = Serialize(card.suit);
  if (!suit) {
    return std::unexpected(suit.error());
  }
  return std::string{*rank} + *suit;
}

std::expected<std::vector<std::byte>, errors::AppError> JsonSerializer::Serialize(const common::RoundState &roundState) const {
  ZoneScoped;
  nlohmann::json jsonObject;
  jsonObject["board"] = nlohmann::json::array();
  jsonObject["history"] = nlohmann::json::array();

  for (const Card &card : roundState.CommunityCards()) {
    auto serializedCard = json::Serialize(card);
    if (!serializedCard) {
      SPDLOG_ERROR("board_card_serialize_failed error=[{}]", serializedCard.error().what());
      return std::unexpected(serializedCard.error());
    }
    jsonObject["board"].emplace_back(std::move(*serializedCard));
  }

  for (const common::Action &action : roundState.prevActions) {
    auto serializedAction = json::Serialize(action);
    if (!serializedAction) {
      SPDLOG_ERROR("history_action_serialize_failed error=[{}]", serializedAction.error().what());
      return std::unexpected(serializedAction.error());
    }
    jsonObject["history"].emplace_back(std::move(*serializedAction));
  }

  const std::string serialized = jsonObject.dump();
  SPDLOG_DEBUG("state_serialized payload=[{}]", serialized);
  const auto *bytePtr = reinterpret_cast<const std::byte *>(serialized.data());
  return std::vector<std::byte>(bytePtr, bytePtr + serialized.size());
}

std::expected<common::Action, errors::AppError> JsonSerializer::Deserialize(const std::span<const std::byte> payload) const {
  ZoneScoped;
  constexpr auto isInvalidJson = [](const nlohmann::json &jsonValue) { return jsonValue.is_discarded() || !jsonValue.is_string(); };
  constexpr auto isInvalidAmount = [](const std::errc parseError, const char *parseEnd, const std::string_view amountView) {
    return parseError != std::errc{} || parseEnd != amountView.data() + amountView.size();
  };

  const nlohmann::json parsedJson = nlohmann::json::parse(payload, nullptr, false);
  if (isInvalidJson(parsedJson)) {
    SPDLOG_ERROR("action_deserialize_failed reason=invalid_json payload_bytes={}", payload.size());
    return std::unexpected(errors::AppError(errors::ClientError::BadRequest, "action payload is not a valid json string"));
  }

  const std::string actionText = parsedJson.get<std::string>();
  SPDLOG_DEBUG("action_payload_parsed text=[{}]", actionText);
  if (actionText.empty()) {
    return std::unexpected(errors::AppError(errors::ClientError::InvalidAction, "action payload is empty"));
  }

  const auto parseRaiseAmount = [&](const std::string_view amountView) -> std::expected<common::Action, errors::AppError> {
    if (amountView.empty()) {
      return std::unexpected(errors::AppError(errors::ClientError::InvalidAction, std::format("missing raise amount in action=[{}]", actionText)));
    }
    common::TMoney amount{0};
    const auto [parseEnd, parseError] = std::from_chars(amountView.data(), amountView.data() + amountView.size(), amount);
    if (isInvalidAmount(parseError, parseEnd, amountView)) {
      SPDLOG_ERROR("action_deserialize_failed reason=invalid_amount text=[{}]", actionText);
      return std::unexpected(errors::AppError(errors::ClientError::InvalidAction, std::format("invalid raise amount in action=[{}]", actionText)));
    }
    return common::Action{.command = common::Command::Raise, .amount = amount};
  };

  const std::string_view actionView{actionText};
  switch (actionView.front()) {
  case 'C':
    return common::Action{.command = common::Command::CheckCall, .amount = 0};
  case 'F':
    return common::Action{.command = common::Command::Fold, .amount = 0};
  case 'R':
  case 'A':
    return parseRaiseAmount(actionView.substr(1));
  default:
    SPDLOG_ERROR("action_deserialize_failed reason=unknown_command text=[{}]", actionText);
    return std::unexpected(errors::AppError(errors::ClientError::InvalidAction, std::format("unknown action command in action=[{}]", actionText)));
  }
}

}
