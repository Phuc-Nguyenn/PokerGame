#pragma once

#include "Common.hpp"
#include "Error.hpp"

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <vector>

namespace poker::serializer {

class ISerializer {
public:
  virtual ~ISerializer() = default;

  virtual std::expected<std::vector<std::byte>, errors::AppError> Serialize(const common::RoundState &roundState) const = 0;

  virtual std::expected<common::Action, errors::AppError> Deserialize(std::span<const std::byte> payload) const = 0;
};

namespace json {

std::expected<std::string, errors::AppError> Serialize(common::Action action);

std::expected<std::string, errors::AppError> Serialize(Suit suit);

std::expected<char, errors::AppError> Serialize(Rank rank);

std::expected<std::string, errors::AppError> Serialize(Card card);

class JsonSerializer : public ISerializer {
public:
  std::expected<std::vector<std::byte>, errors::AppError> Serialize(const common::RoundState &roundState) const override;

  std::expected<common::Action, errors::AppError> Deserialize(std::span<const std::byte> payload) const override;
};

}
}
