#pragma once

#include <cstdint>
#include <format>
#include <source_location>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

namespace poker {
namespace errors {

struct AppError {
  std::error_code code;
  std::string context;
  std::source_location location;
  bool isRetryable{false};

  template <typename AppErrorEnum>
    requires std::is_error_code_enum_v<AppErrorEnum>
  explicit AppError(const AppErrorEnum errorCode, std::string context, const bool isRetryable = false,
                    const std::source_location location = std::source_location::current())
      : code(errorCode), context(std::move(context)), location(location), isRetryable(isRetryable) {}

  explicit AppError(const std::error_code errorCode, std::string context, const bool isRetryable = false,
                    const std::source_location location = std::source_location::current())
      : code(errorCode), context(std::move(context)), location(location), isRetryable(isRetryable) {}

  std::string what() const {
    return std::format("Error=[{}] Context=[{}] Function=[{}] Location=[{}:{}]", code.message(), context,
                       location.function_name(), location.file_name(), location.line());
  }

  bool IsRetryable() const { return isRetryable; }
};

enum class ConfigError : std::uint8_t {
  NoError = 0,
  FileOpenFailed,
  InvalidConfig,
  EmptyConfig,
  ParseError,
  MissingField,
  InvalidFieldType,
  InvalidFieldValue,
};

enum class ConnectionError : std::uint8_t {
  NoError = 0,
  ResolveFailed,
  ConnectFailed,
  WriteFailed,
  ReadFailed,
  AlreadyConnected,
};

enum class ClientError : std::uint8_t {
  NoError = 0,
  BadRequest,
  InvalidAction,
  RaiseLessThanBB,
  RaiseLessThanPrevRaise,
  NotEnoughMoney,
};

enum class SimError : std::uint8_t {
  NoError = 0,
  NoAction,
  StateNotHandled,
  NoCardsLeft,
  NoEligiblePlayersInShowdownTier,
  SerializationFailed,
};

struct SimErrorCategory : std::error_category {
  const char *name() const noexcept override { return "Simulator Error"; }
  std::string message(int errorValue) const override;
};

struct ClientErrorCategory : std::error_category {
  const char *name() const noexcept override { return "Client Error"; }
  std::string message(int errorValue) const override;
};

struct ConfigErrorCategory : std::error_category {
  const char *name() const noexcept override { return "Configuration Error"; }
  std::string message(int errorValue) const override;
};

struct ConnectionErrorCategory : std::error_category {
  const char *name() const noexcept override { return "Connection Error"; }
  std::string message(int errorValue) const override;
};

const std::error_category &GetSimErrorCategory();
const std::error_category &GetClientErrorCategory();
const std::error_category &GetConfigErrorCategory();
const std::error_category &GetConnectionErrorCategory();

std::error_code make_error_code(SimError error);
std::error_code make_error_code(ClientError error);
std::error_code make_error_code(ConfigError error);
std::error_code make_error_code(ConnectionError error);

}
}

template <> struct std::is_error_code_enum<poker::errors::SimError> : true_type {};

template <> struct std::is_error_code_enum<poker::errors::ClientError> : true_type {};

template <> struct std::is_error_code_enum<poker::errors::ConfigError> : true_type {};

template <> struct std::is_error_code_enum<poker::errors::ConnectionError> : true_type {};
