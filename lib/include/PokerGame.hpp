#pragma once

#include <boost/asio/io_context.hpp>
#include <cassert>
#include <expected>

#include "Error.hpp"
#include "GameConfig.hpp"
#include "PlayerBase.hpp"
#include "PokerEngine.hpp"
#include "Types.hpp"

namespace boost::filesystem {
class path;
}

namespace poker {
class PokerGame {
public:

  PokerGame();
  PokerGame(const PokerGame &) = delete;
  PokerGame &operator=(const PokerGame &) = delete;

  /**
   * Initialise the poker game
   */
  std::expected<void, errors::AppError> Init(const boost::filesystem::path &file);

  /**
   * Start the poker game's main loop which repetitively executes every round
   */
  std::expected<void, errors::AppError> Start();

  /**
   * Stop the poker game, allowing no more actions to be done, and closing of
   * connections Performs any nessecary cleanup logic
   */
  std::expected<void, errors::AppError> Stop();

private:
  std::expected<void, errors::AppError> ConnectPlayers();

  static std::unique_ptr<PlayerBase> CreatePlayer(const config::GameConfig &gameConfig, config::PlayerConfig config);

  std::expected<config::AppConfig, errors::AppError> ReadConfig(const boost::filesystem::path &file);

  boost::asio::io_context ctx_;

  // do not sort or change the ordering as this order determines the seat order around the table
  // TODO: possibly add a player seat id to make this more robust
  types::PlayerContainer players_{};
  config::GameConfig config_{};
  PokerEngine<types::PokerGameTraits> engine_;
};
}; // namespace poker
