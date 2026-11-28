#ifndef TCP_CONNECTION_H
#define TCP_CONNECTION_H

#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>


// One TCP connection that exchanges whole messages instead of a raw byte stream.
//
// TCP only guarantees that bytes arrive in order, it doesn't keep message boundaries:
// one send of 100 bytes may arrive as 60 + 40 bytes, and two sends may arrive glued together.
// So every message is sent as a frame:
//
//     [4 bytes: payload size, big-endian][payload]
//
// and the reader first reads the size, then exactly that many bytes.
//
// Used by the client, and later by the server for accepted sockets.
// Not thread-safe: call all methods from the thread that runs the socket's io_context.
class TcpConnection : public std::enable_shared_from_this<TcpConnection> {
public:
    // Protects against a broken or malicious peer that announces a huge frame
    // and makes us allocate gigabytes. Big files will be sent in chunks.
    static constexpr std::uint32_t MAX_MESSAGE_SIZE = 1024 * 1024;

    // Messages are raw bytes, std::string is used only as a byte container
    struct Handlers {
        std::function<void(std::string message)> on_message;
        // Called once. error is empty after close(), otherwise it tells why the connection died
        std::function<void(const boost::system::error_code& error)> on_closed;
    };

    // Only through shared_ptr: running reads and writes keep the object alive with shared_from_this()
    static std::shared_ptr<TcpConnection> create(boost::asio::ip::tcp::socket socket);

    void start(Handlers handlers);
    void send(std::string message);
    void close();

private:
    explicit TcpConnection(boost::asio::ip::tcp::socket socket);

    boost::asio::awaitable<void> readLoop();
    boost::asio::awaitable<void> writeLoop();
    void closeWithError(const boost::system::error_code& error);

private:
    boost::asio::ip::tcp::socket m_socket;
    Handlers m_handlers;

    // Frames waiting to be written. std::deque doesn't move existing elements on push_back,
    // so the frame that async_write is sending right now stays valid while new ones are queued.
    std::deque<std::string> m_write_queue;
    bool m_closed = false;
};

#endif  // TCP_CONNECTION_H
