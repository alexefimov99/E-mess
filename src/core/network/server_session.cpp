#include "server_session.h"
#include "network_client.h"


namespace {
template <typename... Visitors>
struct Overloaded : Visitors... {
    using Visitors::operator()...;
};

QString toQString(const protocol::UserId& user_id) {
    return QString::fromStdString(protocol::toText(user_id));
}
}  // namespace

ServerSession::ServerSession(const protocol::KeyPair& key_pair, QObject* parent)
    : QObject(parent)
    , m_key_pair(key_pair)
    , m_network(new NetworkClient(this)) {
    connect(m_network, &NetworkClient::messageReceived, this, &ServerSession::onFrame);
    connect(m_network, &NetworkClient::disconnected, this, &ServerSession::onDisconnected);
}

void ServerSession::connectToServer(const QString& host, const quint16 port) {
    m_host = host;
    m_port = port;
    // From now on requests must not go to the old server
    m_logged_in = false;
    m_alias.clear();
    if (m_connecting || m_network->isConnected()) {
        // The new connection starts in onDisconnected(), when the old one is closed
        m_reconnect_pending = true;
        m_network->disconnectFromServer();
        return;
    }

    m_connecting = true;
    m_network->connectToServer(host, port);
}

void ServerSession::disconnectFromServer() {
    m_reconnect_pending = false;
    m_network->disconnectFromServer();
}

bool ServerSession::isLoggedIn() const {
    return m_logged_in;
}

QString ServerSession::host() const {
    return m_host;
}

quint16 ServerSession::port() const {
    return m_port;
}

QString ServerSession::userId() const {
    return toQString(m_key_pair.userId());
}

QString ServerSession::alias() const {
    return m_alias;
}

bool ServerSession::sendMessage(const QString& user_id, const QString& text) {
    const std::optional<protocol::UserId> recipient = protocol::userIdFromText(user_id.toStdString());
    const QByteArray payload = text.toUtf8();
    if (!m_logged_in || !recipient || static_cast<std::size_t>(payload.size()) > protocol::MAX_PAYLOAD_SIZE) {
        return false;
    }

    send(protocol::Send { *recipient, payload.toStdString() });
    return true;
}

bool ServerSession::registerAlias(const QString& alias) {
    if (!m_logged_in) {
        return false;
    }
    send(protocol::RegisterAlias { alias.toStdString() });
    return true;
}

bool ServerSession::resolveAlias(const QString& alias) {
    if (!m_logged_in) {
        return false;
    }
    send(protocol::ResolveAlias { alias.toStdString() });
    return true;
}

void ServerSession::onFrame(const QByteArray& frame) {
    const std::optional<protocol::Message> message = protocol::decode(std::string_view(frame.constData(), frame.size()));
    if (!message) {
        dropConnection(tr("The server sent a broken message"));
        return;
    }

    std::visit(Overloaded {
        [&](const protocol::Challenge& challenge) {
            if (challenge.version != protocol::PROTOCOL_VERSION) {
                dropConnection(tr("The server uses another version of the protocol"));
                return;
            }
            // Signing the nonce proves that we own the secret key of our id
            const protocol::Signature signature = m_key_pair.sign(protocol::authData(challenge.nonce));
            send(protocol::Auth { m_key_pair.userId(), signature });
        },
        [&](const protocol::AuthOk&) {
            m_connecting = false;
            m_logged_in = true;
            emit loggedIn();
        },
        [&](const protocol::Deliver& deliver) {
            emit messageReceived(toQString(deliver.from), QString::fromStdString(deliver.from_alias),
                                 QString::fromUtf8(deliver.payload));
        },
        [&](const protocol::AliasRegistered& registered) {
            m_alias = QString::fromStdString(registered.alias);
            emit aliasRegistered(m_alias);
        },
        [&](const protocol::AliasResolved& resolved) {
            emit aliasResolved(QString::fromStdString(resolved.alias), toQString(resolved.user_id));
        },
        [&](const protocol::Error& error) {
            onError(error);
        },
        [&](const auto&) {
            // Messages that only a client sends: a correct server never sends them
        },
    }, *message);
}

void ServerSession::onDisconnected(const QString& reason) {
    m_connecting = false;
    m_logged_in = false;
    m_alias.clear();
    emit disconnected(m_drop_reason.isEmpty() ? reason : m_drop_reason);
    m_drop_reason.clear();

    if (m_reconnect_pending) {
        m_reconnect_pending = false;
        m_connecting = true;
        m_network->connectToServer(m_host, m_port);
    }
}

void ServerSession::onError(const protocol::Error& error) {
    const QString detail = QString::fromStdString(error.detail);
    switch (error.code) {
    case protocol::ErrorCode::RECIPIENT_OFFLINE:
        emit messageNotDelivered(detail);
        break;
    case protocol::ErrorCode::ALIAS_INVALID:
        emit aliasRejected(detail, tr("Use 3-32 latin letters, digits, '_' or '-', starting with a letter"));
        break;
    case protocol::ErrorCode::ALIAS_TAKEN:
        emit aliasRejected(detail, tr("This name is already taken"));
        break;
    case protocol::ErrorCode::ALIAS_NOT_FOUND:
        emit aliasNotFound(detail);
        break;
    }
}

void ServerSession::send(const protocol::Message& message) {
    m_network->sendMessage(QByteArray::fromStdString(protocol::encode(message)));
}

void ServerSession::dropConnection(const QString& reason) {
    m_drop_reason = reason;
    m_network->disconnectFromServer();
}
