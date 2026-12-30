#pragma once

#include "AppConfig.hpp"
#include "Error.hpp"
#include "Evaluator/EvaluatorDpHash.hpp"
#include "PlayerBase.hpp"
#include "PokerEngine.hpp"
#include "Types.hpp"

#include <boost/asio/io_context.hpp>
#include <expected>

namespace boost::filesystem {
class path;
}

namespace poker {

class PokerGame {
public:
  PokerGame();
  PokerGame(const PokerGame &) = delete;
  PokerGame &operator=(const PokerGame &) = delete;

  std::expected<void, errors::AppError> Init(const boost::filesystem::path &configFile);

  std::expected<void, errors::AppError> Start();

  void Stop();

private:
  std::expected<void, errors::AppError> ConnectPlayers();

  std::expected<config::AppConfig, errors::AppError> ReadConfig(const boost::filesystem::path &configFile);

  boost::asio::io_context ioContext_;

  // Ordering determines table seat order; do not reorder.
  types::PlayerContainer players_{};
  config::GameConfig config_{};
  PokerEngine<types::PokerGameTraits> engine_;
};

}
