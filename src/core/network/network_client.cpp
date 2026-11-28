#include "network_client.h"
#include "tcp_client.h"


NetworkClient::NetworkClient(QObject* parent)
    : QObject(parent) {
    // These callbacks run on the network thread. invokeMethod with Qt::QueuedConnection
    // puts the call into the event queue of this object's thread, so the signals are emitted there.
    TcpClient::Callbacks callbacks;
    callbacks.on_connected = [this] {
        QMetaObject::invokeMethod(this, [this] { emit connected(); }, Qt::QueuedConnection);
    };
    callbacks.on_message = [this](std::string message) {
        QMetaObject::invokeMethod(this, [this, data = QByteArray::fromStdString(message)] {
            emit messageReceived(data);
        }, Qt::QueuedConnection);
    };
    callbacks.on_disconnected = [this](const std::string& reason) {
        QMetaObject::invokeMethod(this, [this, text = QString::fromStdString(reason)] {
            emit disconnected(text);
        }, Qt::QueuedConnection);
    };

    m_client = std::make_unique<TcpClient>(std::move(callbacks));
}

NetworkClient::~NetworkClient() {
    // Stop the network thread while this object is still whole: its callbacks use `this`.
    // Calls already queued for this object are dropped by Qt when it is destroyed.
    m_client.reset();
}

void NetworkClient::connectToServer(const QString& host, const quint16 port) {
    m_client->connect(host.toStdString(), port);
}

bool NetworkClient::sendMessage(const QByteArray& message) {
    return m_client->send(message.toStdString());
}

void NetworkClient::disconnectFromServer() {
    m_client->disconnect();
}

bool NetworkClient::isConnected() const {
    return m_client->isConnected();
}
