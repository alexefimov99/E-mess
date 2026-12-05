#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <boost/asio/awaitable.hpp>
#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace protocol {
class TcpConnection;
}


// Client side of the network: connects to a server and exchanges messages with it.
//
// It has its own thread with an io_context event loop, so network waits never block the UI.
// Public methods may be called from any thread: they only hand the work over to the network thread.
// Callbacks are called on the network thread, so don't touch widgets from them.
// NetworkClient forwards them to the UI thread as Qt signals.
class TcpClient {
public:
    struct Callbacks {
        std::function<void()> on_connected;
        std::function<void(std::string message)> on_message;
        // After a failed connect, a lost connection or disconnect()
        std::function<void(const std::string& reason)> on_disconnected;
    };

    explicit TcpClient(Callbacks callbacks);
    // Stops the network thread. Once it returns, no callback is running or will be called
    ~TcpClient();

    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;

    // Ignored while already connecting or connected
    void connect(std::string host, std::uint16_t port);
    // false if there is no connection or the message is larger than protocol::MAX_FRAME_SIZE
    bool send(std::string message);
    void disconnect();

    bool isConnected() const;

private:
    enum class State {
        DISCONNECTED,
        CONNECTING,
        CONNECTED
    };

    boost::asio::awaitable<void> doConnect(std::string host, std::uint16_t port);
    void setDisconnected(const boost::system::error_code& error);

private:
    Callbacks m_callbacks;

    boost::asio::io_context m_io_context;
    // Keeps io_context::run() from returning while there is nothing to do
    boost::asio::executor_work_guard<boost::asio::io_context::executor_type> m_work_guard;

    // Used only on the network thread
    boost::asio::ip::tcp::resolver m_resolver;
    std::optional<boost::asio::ip::tcp::socket> m_connecting_socket;
    std::shared_ptr<protocol::TcpConnection> m_connection;
    bool m_disconnect_requested = false;

    // Changed only on the network thread, read from any thread
    std::atomic<State> m_state = State::DISCONNECTED;

    // Declared last: the thread starts when all other members are ready
    std::thread m_thread;
};

#endif  // TCP_CLIENT_H
