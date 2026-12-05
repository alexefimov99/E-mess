#ifndef FAKE_SERVER_H
#define FAKE_SERVER_H

#include "test_servers.h"

#include "protocol/identity.h"
#include "protocol/messages.h"


namespace test_network {

// Plays the server side of the messenger protocol in client tests: sends the challenge,
// checks the signature, shows the test what the client sends and lets it answer
class FakeServer {
public:
    explicit FakeServer(const std::uint8_t protocol_version = protocol::PROTOCOL_VERSION)
        : m_protocol_version(protocol_version)
        , m_acceptor(m_io_context, {asio::ip::address_v4::loopback(), 0}) {
        asio::co_spawn(m_io_context, acceptLoop(), asio::detached);
        m_thread = std::thread([this] { m_io_context.run(); });
    }

    ~FakeServer() {
        m_io_context.stop();
        m_thread.join();
    }

    std::uint16_t port() const {
        return m_acceptor.local_endpoint().port();
    }

    // Sends to the client that connected last
    void send(const protocol::Message& message) {
        asio::post(m_io_context, [this, frame = protocol::encode(message)]() mutable {
            if (m_connection) {
                m_connection->send(std::move(frame));
            }
        });
    }

    void closeConnection() {
        asio::post(m_io_context, [this] {
            if (m_connection) {
                m_connection->close();
            }
        });
    }

    // Everything the clients send, starting with Auth
    EventQueue<protocol::Message> received;

private:
    asio::awaitable<void> acceptLoop() {
        for (;;) {
            auto [error, socket] = co_await m_acceptor.async_accept(asio::as_tuple(asio::use_awaitable));
            if (error) {
                co_return;
            }

            const protocol::Nonce nonce = protocol::randomNonce();
            m_connection = TcpConnection::create(std::move(socket));
            std::weak_ptr<TcpConnection> weak_connection = m_connection;
            m_connection->start({
                .on_message = [this, weak_connection, nonce](std::string frame) {
                    std::optional<protocol::Message> message = protocol::decode(frame);
                    if (!message) {
                        return;
                    }
                    if (const auto* auth = std::get_if<protocol::Auth>(&*message)) {
                        if (auto connection = weak_connection.lock()) {
                            if (protocol::verify(auth->user_id, protocol::authData(nonce), auth->signature)) {
                                connection->send(protocol::encode(protocol::AuthOk {}));
                            } else {
                                connection->close();
                            }
                        }
                    }
                    received.push(std::move(*message));
                },
                .on_closed = {},
            });
            m_connection->send(protocol::encode(protocol::Challenge { m_protocol_version, nonce }));
        }
    }

    std::uint8_t m_protocol_version;
    asio::io_context m_io_context;
    tcp::acceptor m_acceptor;
    std::shared_ptr<TcpConnection> m_connection;
    std::thread m_thread;
};

template <typename T>
std::optional<T> popAs(EventQueue<protocol::Message>& messages) {
    std::optional<protocol::Message> message = messages.pop();
    if (!message || !std::holds_alternative<T>(*message)) {
        return std::nullopt;
    }
    return std::get<T>(*message);
}

}  // namespace test_network

#endif  // FAKE_SERVER_H
