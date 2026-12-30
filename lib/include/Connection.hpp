#pragma once

#include "Error.hpp"

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http/span_body.hpp>
#include <boost/beast/http/vector_body.hpp>
#include <boost/core/noncopyable.hpp>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

class Connection : private boost::noncopyable {
public:
  Connection(boost::asio::any_io_executor executor, std::string host, std::uint16_t port);

  std::expected<std::vector<std::byte>, poker::errors::AppError> SendRecv(std::span<const std::byte> payload, std::string_view path);

private:
  boost::asio::any_io_executor executor_;
  boost::asio::ip::tcp::resolver resolver_;
  boost::beast::tcp_stream stream_;
  std::string host_;
  std::uint16_t port_;
};
