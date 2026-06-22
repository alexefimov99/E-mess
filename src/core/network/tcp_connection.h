#ifndef NETWORKCLIENT_H
#define NETWORKCLIENT_H

#include <utility>

#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <boost/asio/ssl.hpp>


class Logger;

namespace asio = boost::asio;
// namespace ssl = boost::asio::ssl;
using tcp = asio::ip::tcp;


class TcpConnection : public std::enable_shared_from_this<TcpConnection> {
public:
    struct Observer {
        virtual void onReceived(int connection_id, const char* data, size_t size);
        virtual void onConnectionClosed(int connection_id);
    };

    static std::shared_ptr<TcpConnection> create(boost::asio::ip::tcp::socket&& socket,
                                                 Observer& observer,
                                                 int id = 0);

    void startReading();
    void send(const char* data, size_t size);
    void close();

private:
    TcpConnection(boost::asio::ip::tcp::socket&& socket, Observer& observer, int id);
    void doRead();
    void doWrite();

private:
    std::shared_ptr<Logger> m_log;

    boost::asio::ip::tcp::socket m_socket;

    boost::asio::streambuf m_read_buffer;
    boost::asio::streambuf m_write_buffer;

    std::mutex m_write_buffer_mutex;
    Observer& m_observer;

    bool m_is_reading;
    bool m_is_writting;
    int m_id;
};

class TcpClient : private TcpConnection::Observer {
public:
    struct Observer {
        virtual void onConnected();
        virtual void onReceived(const char* data, size_t size);
        virtual void onDisconnected();
    };

    TcpClient(boost::asio::io_context& io_context, Observer& observer);

    void connect(const boost::asio::ip::tcp::endpoint& endpoint);
    void send(const char* data, size_t size);
    void disconnect();

private:
    void onReceived(int connection_id, const char* data, size_t size) override;
    void onConnectionClosed(int connection_id) override;

private:
    std::shared_ptr<Logger> m_log;

    boost::asio::io_context& m_io_context;
    std::shared_ptr<TcpConnection> m_connection;
    Observer& m_observer;
};

#endif // NETWORKCLIENT_H
