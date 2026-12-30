#include "Error.hpp"

namespace poker {
namespace errors {

const std::error_category &GetSimErrorCategory() {
  static const SimErrorCategory instance;
  return instance;
}

const std::error_category &GetClientErrorCategory() {
  static const ClientErrorCategory instance;
  return instance;
}

const std::error_category &GetConfigErrorCategory() {
  static const ConfigErrorCategory instance;
  return instance;
}

const std::error_category &GetConnectionErrorCategory() {
  static const ConnectionErrorCategory instance;
  return instance;
}

std::string SimErrorCategory::message(const int errorValue) const {
  switch (static_cast<SimError>(errorValue)) {
  case SimError::NoError:
    return "No error";
  case SimError::NoAction:
    return "No action";
  case SimError::StateNotHandled:
    return "State not handled";
  case SimError::NoCardsLeft:
    return "No cards left";
  case SimError::NoEligiblePlayersInShowdownTier:
    return "No eligible players in showdown tier";
  case SimError::SerializationFailed:
    return "Failed to serialize game state";
  default:
    return "Unknown error";
  }
}

std::string ClientErrorCategory::message(const int errorValue) const {
  switch (static_cast<ClientError>(errorValue)) {
  case ClientError::NoError:
    return "No error";
  case ClientError::BadRequest:
    return "Bad request";
  case ClientError::InvalidAction:
    return "Invalid action";
  case ClientError::RaiseLessThanBB:
    return "Raise amount is less than big blind";
  case ClientError::RaiseLessThanPrevRaise:
    return "Raise amount is less than previous raise";
  case ClientError::NotEnoughMoney:
    return "Not enough money";
  default:
    return "Unknown error";
  }
}

std::string ConfigErrorCategory::message(const int errorValue) const {
  switch (static_cast<ConfigError>(errorValue)) {
  case ConfigError::NoError:
    return "No error";
  case ConfigError::FileOpenFailed:
    return "Failed to open configuration file";
  case ConfigError::InvalidConfig:
    return "Invalid configuration";
  case ConfigError::EmptyConfig:
    return "Empty configuration";
  case ConfigError::ParseError:
    return "Failed to parse configuration";
  case ConfigError::MissingField:
    return "Missing required configuration field";
  case ConfigError::InvalidFieldType:
    return "Invalid configuration field type";
  case ConfigError::InvalidFieldValue:
    return "Invalid configuration field value";
  default:
    return "Unknown error";
  }
}

std::string ConnectionErrorCategory::message(const int errorValue) const {
  switch (static_cast<ConnectionError>(errorValue)) {
  case ConnectionError::NoError:
    return "No error";
  case ConnectionError::ResolveFailed:
    return "Failed to resolve host";
  case ConnectionError::ConnectFailed:
    return "Failed to connect to host";
  case ConnectionError::WriteFailed:
    return "Failed to write HTTP request";
  case ConnectionError::ReadFailed:
    return "Failed to read HTTP response";
  case ConnectionError::AlreadyConnected:
    return "Already connected";
  default:
    return "Unknown error";
  }
}

std::error_code make_error_code(const SimError error) { return {static_cast<int>(error), GetSimErrorCategory()}; }

std::error_code make_error_code(const ClientError error) { return {static_cast<int>(error), GetClientErrorCategory()}; }

std::error_code make_error_code(const ConfigError error) { return {static_cast<int>(error), GetConfigErrorCategory()}; }

std::error_code make_error_code(const ConnectionError error) { return {static_cast<int>(error), GetConnectionErrorCategory()}; }

}
}
