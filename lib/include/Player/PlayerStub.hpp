#pragma once

#include "PlayerBase.hpp"
#include "PlayerConfig.hpp"
#include <boost/asio/any_io_executor.hpp>
#include <expected>
#include <string_view>

namespace poker {

class PlayerStub : public PlayerBase {
public:
  explicit PlayerStub(const config::GameConfig &gameConfig, config::StubPlayerConfig config = {});

  std::expected<common::Action, errors::AppError> PromptNextAction(common::RoundState state) override;

  std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) override;

  config::StubPlayerConfig config_{};
};

} // namespace poker
