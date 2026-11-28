#include "tcp_connection.h"

#include <boost/asio/as_tuple.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/write.hpp>

#include <array>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;


namespace {
// With this completion token co_await returns std::tuple<error_code, result>
// instead of throwing an exception, so errors are handled with plain if's
constexpr auto use_nothrow_awaitable = asio::as_tuple(asio::use_awaitable);

constexpr std::size_t HEADER_SIZE = 4;
using Header = std::array<std::uint8_t, HEADER_SIZE>;

// Big-endian ("network byte order"): both sides read the size the same way
// regardless of their processor architecture
Header encodeHeader(const std::uint32_t size) {
    return {
        static_cast<std::uint8_t>(size >> 24),
        static_cast<std::uint8_t>(size >> 16),
        static_cast<std::uint8_t>(size >> 8),
        static_cast<std::uint8_t>(size),
    };
}

std::uint32_t decodeHeader(const Header& header) {
    return std::uint32_t{header[0]} << 24
         | std::uint32_t{header[1]} << 16
         | std::uint32_t{header[2]} << 8
         | std::uint32_t{header[3]};
}
}  // namespace

std::shared_ptr<TcpConnection> TcpConnection::create(tcp::socket socket) {
    return std::shared_ptr<TcpConnection>(new TcpConnection(std::move(socket)));
}

TcpConnection::TcpConnection(tcp::socket socket)
    : m_socket(std::move(socket)) {}

void TcpConnection::start(Handlers handlers) {
    m_handlers = std::move(handlers);

    // co_spawn runs a coroutine on the socket's io_context. The lambda holds `self`,
    // so the connection can't be destroyed while the read loop is waiting for data.
    asio::co_spawn(m_socket.get_executor(),
                   [self = shared_from_this()] { return self->readLoop(); },
                   asio::detached);
}

void TcpConnection::send(std::string message) {
    if (m_closed || message.size() > MAX_MESSAGE_SIZE) {
        return;
    }

    const Header header = encodeHeader(static_cast<std::uint32_t>(message.size()));
    std::string frame;
    frame.reserve(HEADER_SIZE + message.size());
    frame.append(reinterpret_cast<const char*>(header.data()), header.size());
    frame.append(message);

    // A non-empty queue means the write loop is already running and will pick the frame up
    const bool writing = !m_write_queue.empty();
    m_write_queue.push_back(std::move(frame));
    if (!writing) {
        asio::co_spawn(m_socket.get_executor(),
                       [self = shared_from_this()] { return self->writeLoop(); },
                       asio::detached);
    }
}

void TcpConnection::close() {
    closeWithError({});
}

asio::awaitable<void> TcpConnection::readLoop() {
    while (!m_closed) {
        // Local variables of a coroutine live in its frame, so the buffers stay valid
        // while co_await waits for the data. async_read (unlike async_read_some)
        // completes only when the whole buffer is filled.
        Header header {};
        auto [header_error, header_size] =
            co_await asio::async_read(m_socket, asio::buffer(header), use_nothrow_awaitable);
        if (header_error) {
            closeWithError(header_error);
            co_return;
        }

        const std::uint32_t message_size = decodeHeader(header);
        if (message_size > MAX_MESSAGE_SIZE) {
            closeWithError(asio::error::message_size);
            co_return;
        }

        std::string message(message_size, '\0');
        auto [message_error, read_size] =
            co_await asio::async_read(m_socket, asio::buffer(message), use_nothrow_awaitable);
        if (message_error) {
            closeWithError(message_error);
            co_return;
        }

        if (m_handlers.on_message) {
            m_handlers.on_message(std::move(message));
        }
    }
}

// Only one write loop runs at a time: two async_write calls on one socket
// could interleave their bytes and break the frames
asio::awaitable<void> TcpConnection::writeLoop() {
    while (!m_closed && !m_write_queue.empty()) {
        // async_write keeps writing until the whole frame is sent (async_write_some may send a part)
        auto [error, written_size] =
            co_await asio::async_write(m_socket, asio::buffer(m_write_queue.front()), use_nothrow_awaitable);
        if (error) {
            closeWithError(error);
            co_return;
        }

        m_write_queue.pop_front();
    }
}

void TcpConnection::closeWithError(const boost::system::error_code& error) {
    if (m_closed) {
        return;
    }
    m_closed = true;

    // Pending reads and writes complete with operation_aborted and their loops exit
    boost::system::error_code ignored;
    m_socket.shutdown(tcp::socket::shutdown_both, ignored);
    m_socket.close(ignored);

    if (m_handlers.on_closed) {
        m_handlers.on_closed(error);
    }
}
