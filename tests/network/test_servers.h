#ifndef TEST_SERVERS_H
#define TEST_SERVERS_H

#include "protocol/tcp_connection.h"

#include <boost/asio/as_tuple.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/post.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/write.hpp>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>


namespace test_network {

namespace asio = boost::asio;
using tcp = asio::ip::tcp;
using protocol::TcpConnection;

// The network thread pushes events, the test thread waits for them
template <typename T>
class EventQueue {
public:
    void push(T value) {
        {
            std::lock_guard lock(m_mutex);
            m_items.push_back(std::move(value));
        }
        m_condition.notify_all();
    }

    std::optional<T> pop(const std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
        std::unique_lock lock(m_mutex);
        if (!m_condition.wait_for(lock, timeout, [this] { return !m_items.empty(); })) {
            return std::nullopt;
        }

        T value = std::move(m_items.front());
        m_items.pop_front();
        return value;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_condition;
    std::deque<T> m_items;
};

inline std::string frame(const std::string& payload) {
    const auto size = static_cast<std::uint32_t>(payload.size());
    const std::string header { char(size >> 24), char(size >> 16), char(size >> 8), char(size) };
    return header + payload;
}

// Sends every received message back to its sender
class EchoServer {
public:
    EchoServer()
        : m_acceptor(m_io_context, {asio::ip::address_v4::loopback(), 0}) {
        asio::co_spawn(m_io_context, acceptLoop(), asio::detached);
        m_thread = std::thread([this] { m_io_context.run(); });
    }

    ~EchoServer() {
        m_io_context.stop();
        m_thread.join();
    }

    std::uint16_t port() const {
        return m_acceptor.local_endpoint().port();
    }

    // The client may report "connected" before the server has accepted the socket
    bool waitForConnection() {
        return m_accepted.pop().has_value();
    }

    void closeConnections() {
        asio::post(m_io_context, [this] {
            for (const auto& connection : m_connections) {
                connection->close();
            }
            m_connections.clear();
        });
    }

private:
    asio::awaitable<void> acceptLoop() {
        for (;;) {
            auto [error, socket] = co_await m_acceptor.async_accept(asio::as_tuple(asio::use_awaitable));
            if (error) {
                co_return;
            }

            auto connection = TcpConnection::create(std::move(socket));
            // weak_ptr: a shared_ptr captured in the connection's own handler would never be freed
            std::weak_ptr<TcpConnection> weak_connection = connection;
            connection->start({
                .on_message = [weak_connection](std::string message) {
                    if (auto connection = weak_connection.lock()) {
                        connection->send(std::move(message));
                    }
                },
                .on_closed = {},
            });
            m_connections.push_back(std::move(connection));
            m_accepted.push(true);
        }
    }

    asio::io_context m_io_context;
    tcp::acceptor m_acceptor;
    std::vector<std::shared_ptr<TcpConnection>> m_connections;
    EventQueue<bool> m_accepted;
    std::thread m_thread;
};

// Accepts one connection and writes arbitrary bytes to it, to check frames
// that arrive in pieces, glued together or with a broken header
class RawServer {
public:
    RawServer()
        : m_acceptor(m_io_context, {asio::ip::address_v4::loopback(), 0}) {}

    std::uint16_t port() const {
        return m_acceptor.local_endpoint().port();
    }

    void accept() {
        m_socket = m_acceptor.accept();
    }

    void write(const std::string& bytes) {
        asio::write(m_socket, asio::buffer(bytes));
    }

    void close() {
        m_socket.close();
    }

private:
    asio::io_context m_io_context;
    tcp::acceptor m_acceptor;
    tcp::socket m_socket { m_io_context };
};

// A port nobody listens on: open a listening socket on a free port and close it again
inline std::uint16_t closedPort() {
    asio::io_context io_context;
    tcp::acceptor acceptor(io_context, {asio::ip::address_v4::loopback(), 0});
    return acceptor.local_endpoint().port();
}

}  // namespace test_network

#endif  // TEST_SERVERS_H
