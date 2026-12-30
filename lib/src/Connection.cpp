#include "Connection.hpp"

#include <boost/beast/http/read.hpp>
#include <boost/beast/http/write.hpp>
#include <boost/beast/version.hpp>
#include <chrono>
#include <format>
#include <spdlog/spdlog.h>
#include <tracy/Tracy.hpp>
#include <utility>

Connection::Connection(boost::asio::any_io_executor executor, std::string host, const std::uint16_t port)
    : executor_(std::move(executor)), resolver_(executor_), stream_(executor_), host_(std::move(host)), port_(port) {}

std::expected<std::vector<std::byte>, poker::errors::AppError> Connection::SendRecv(const std::span<const std::byte> payload,
                                                                                    const std::string_view path) {
  ZoneScoped;
  using poker::errors::AppError;
  using poker::errors::ConnectionError;

  SPDLOG_DEBUG("resolving_endpoints host={} port={}", host_, port_);
  boost::system::error_code errorCode;
  const auto endpoints = resolver_.resolve(host_, std::to_string(port_), errorCode);
  if (errorCode) {
    return std::unexpected(AppError(ConnectionError::ResolveFailed,
                                    std::format("failed to resolve endpoint. host=[{}] port=[{}] error=[{}]", host_, port_, errorCode.message()),
                                    true));
  }

  SPDLOG_DEBUG("endpoints_resolved host={} port={}", endpoints->host_name(), endpoints->service_name());
  stream_.expires_after(std::chrono::seconds(1));

  stream_.connect(endpoints, errorCode);
  if (errorCode) {
    return std::unexpected(AppError(ConnectionError::ConnectFailed,
                                    std::format("failed to connect to endpoint. host=[{}] port=[{}] error=[{}]", host_, port_, errorCode.message()),
                                    true));
  }

  SPDLOG_DEBUG("connection_established host={} port={}", host_, port_);

  SPDLOG_DEBUG("creating_http_request host={} port={} path={}", host_, port_, path);
  boost::beast::http::request<boost::beast::http::span_body<const std::byte>> request{boost::beast::http::verb::post, path, 11};
  request.set(boost::beast::http::field::host, host_);
  request.set(boost::beast::http::field::user_agent, BOOST_BEAST_VERSION_STRING);
  request.set(boost::beast::http::field::content_type, "application/json");
  request.body() = boost::beast::span<const std::byte>{payload.data(), payload.size()};
  request.prepare_payload();

  SPDLOG_DEBUG("writing_http_request host={} port={} path={}", host_, port_, path);
  boost::beast::http::write(stream_, request, errorCode);
  if (errorCode) {
    return std::unexpected(AppError(
        ConnectionError::WriteFailed,
        std::format("failed to write http request. host=[{}] port=[{}] path=[{}] error=[{}]", host_, port_, path, errorCode.message()), true));
  }

  boost::beast::flat_buffer buffer;
  boost::beast::http::response<boost::beast::http::vector_body<std::byte>> response;
  SPDLOG_DEBUG("reading_http_response host={} port={} path={}", host_, port_, path);
  boost::beast::http::read(stream_, buffer, response, errorCode);
  if (errorCode) {
    return std::unexpected(AppError(
        ConnectionError::ReadFailed,
        std::format("failed to read http response. host=[{}] port=[{}] path=[{}] error=[{}]", host_, port_, path, errorCode.message()), true));
  }

  return response.body();
}
