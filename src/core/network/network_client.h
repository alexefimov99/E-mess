#ifndef NETWORK_CLIENT_H
#define NETWORK_CLIENT_H

#include <QByteArray>
#include <QObject>
#include <QString>

#include <memory>

class TcpClient;


// Qt side of the network client. TcpClient reports events on its network thread,
// NetworkClient re-emits them as signals in the thread it lives in (the UI thread),
// so connected slots can safely work with widgets.
class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject* parent = nullptr);
    ~NetworkClient() override;

    void connectToServer(const QString& host, quint16 port);
    // false if there is no connection or the message is too large
    bool sendMessage(const QByteArray& message);
    void disconnectFromServer();

    bool isConnected() const;

signals:
    void connected();
    void messageReceived(const QByteArray& message);
    void disconnected(const QString& reason);

private:
    // A pointer keeps Boost.Asio headers out of every file that includes this one
    std::unique_ptr<TcpClient> m_client;
};

#endif  // NETWORK_CLIENT_H
