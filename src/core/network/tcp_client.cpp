#include "tcp_client.h"

#include "protocol/tcp_connection.h"

#include <boost/asio/as_tuple.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/post.hpp>
#include <boost/asio/use_awaitable.hpp>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;


namespace {
// co_await returns std::tuple<error_code, result> instead of throwing on error
constexpr auto use_nothrow_awaitable = asio::as_tuple(asio::use_awaitable);
}  // namespace

TcpClient::TcpClient(Callbacks callbacks)
    : m_callbacks(std::move(callbacks))
    , m_io_context()
    , m_work_guard(asio::make_work_guard(m_io_context))
    , m_resolver(m_io_context)
    , m_thread([this] { m_io_context.run(); }) {}

TcpClient::~TcpClient() {
    // Drop all pending operations and wait for the network thread to finish
    m_io_context.stop();
    m_thread.join();
}

void TcpClient::connect(std::string host, const std::uint16_t port) {
    asio::co_spawn(m_io_context, doConnect(std::move(host), port), asio::detached);
}

bool TcpClient::send(std::string message) {
    if (!isConnected() || message.size() > protocol::TcpConnection::MAX_MESSAGE_SIZE) {
        return false;
    }

    // post() queues the lambda to run on the network thread, where the socket lives
    asio::post(m_io_context, [this, message = std::move(message)]() mutable {
        if (m_connection) {
            m_connection->send(std::move(message));
        }
    });
    return true;
}

void TcpClient::disconnect() {
    asio::post(m_io_context, [this] {
        if (m_state == State::CONNECTING) {
            // doConnect sees the flag when its current step finishes and reports the disconnect
            m_disconnect_requested = true;
            m_resolver.cancel();
            if (m_connecting_socket) {
                boost::system::error_code ignored;
                m_connecting_socket->close(ignored);
            }
        } else if (m_connection) {
            // on_closed resets m_connection, the local copy keeps the object alive until close() returns
            const std::shared_ptr<protocol::TcpConnection> connection = m_connection;
            connection->close();
        }
    });
}

bool TcpClient::isConnected() const {
    return m_state == State::CONNECTED;
}

asio::awaitable<void> TcpClient::doConnect(std::string host, const std::uint16_t port) {
    if (m_state != State::DISCONNECTED) {
        co_return;
    }
    m_state = State::CONNECTING;

    // DNS lookup: "relay.example.com" -> list of IP addresses. "127.0.0.1" is returned as is
    auto [resolve_error, endpoints] =
        co_await m_resolver.async_resolve(host, std::to_string(port), use_nothrow_awaitable);
    if (resolve_error || m_disconnect_requested) {
        setDisconnected(resolve_error);
        co_return;
    }

    // Tries the resolved addresses one by one until one of them accepts the connection
    m_connecting_socket.emplace(m_io_context);
    auto [connect_error, endpoint] =
        co_await asio::async_connect(*m_connecting_socket, endpoints, use_nothrow_awaitable);
    tcp::socket socket = std::move(*m_connecting_socket);
    m_connecting_socket.reset();
    if (connect_error || m_disconnect_requested) {
        setDisconnected(connect_error);
        co_return;
    }

    m_connection = protocol::TcpConnection::create(std::move(socket));
    m_state = State::CONNECTED;
    if (m_callbacks.on_connected) {
        m_callbacks.on_connected();
    }

    m_connection->start({
        .on_message = [this](std::string message) {
            if (m_callbacks.on_message) {
                m_callbacks.on_message(std::move(message));
            }
        },
        .on_closed = [this](const boost::system::error_code& error) {
            setDisconnected(error);
        },
    });
}

void TcpClient::setDisconnected(const boost::system::error_code& error) {
    const std::string reason = error && !m_disconnect_requested ? error.message() : "Disconnected by client";

    m_connection.reset();
    m_disconnect_requested = false;
    m_state = State::DISCONNECTED;

    if (m_callbacks.on_disconnected) {
        m_callbacks.on_disconnected(reason);
    }
}
