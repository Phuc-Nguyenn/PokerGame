#pragma once

#include <boost/asio/any_io_executor.hpp>
#include <expected>
#include <memory>
#include <string_view>

#include "Connection.hpp"
#include "PlayerBase.hpp"
#include "PlayerConfig.hpp"
#include "Serializer.hpp"

namespace poker {

class HttpPlayer : public PlayerBase {
public:
  HttpPlayer(const config::GameConfig &gameConfig, config::HttpPlayerConfig config);

  std::expected<common::Action, errors::AppError> PromptNextAction(common::RoundState state) override;

  std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) override;

private:
  std::unique_ptr<Connection> connection_;
  poker::serializer::json::JsonSerializer serializer_;
  config::HttpPlayerConfig config_;
};

} // namespace poker
