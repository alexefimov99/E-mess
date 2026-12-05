#ifndef SERVER_SESSION_H
#define SERVER_SESSION_H

#include "protocol/identity.h"
#include "protocol/messages.h"

#include <QObject>
#include <QString>

class NetworkClient;


// The messenger protocol on top of NetworkClient: logs in with the user's key, sends and
// receives messages, registers the name for the invite link and finds people by their names.
//
// Logging in: right after connecting the server sends a random nonce (Challenge). We sign it
// with the secret key and send the signature together with our id (Auth). The server checks
// the signature with the id, which is our public key, and answers AuthOk. Only after that
// the server accepts other requests.
//
// User ids are passed around as text, see protocol::toText().
class ServerSession : public QObject {
    Q_OBJECT
public:
    explicit ServerSession(const protocol::KeyPair& key_pair, QObject* parent = nullptr);

    // Switches to another server if connected to one already
    void connectToServer(const QString& host, quint16 port);
    void disconnectFromServer();

    bool isLoggedIn() const;
    QString host() const;
    quint16 port() const;
    QString userId() const;
    // The invite link name the server has confirmed during this session
    QString alias() const;

    // false if not logged in, the id is broken or the text is too long
    bool sendMessage(const QString& user_id, const QString& text);
    // false if not logged in. The answer comes as aliasRegistered() or aliasRejected()
    bool registerAlias(const QString& alias);
    // false if not logged in. The answer comes as aliasResolved() or aliasNotFound()
    bool resolveAlias(const QString& alias);

signals:
    void loggedIn();
    void disconnected(const QString& reason);
    void messageReceived(const QString& from_user_id, const QString& from_alias, const QString& text);
    void messageNotDelivered(const QString& to_user_id);
    void aliasRegistered(const QString& alias);
    void aliasRejected(const QString& alias, const QString& reason);
    void aliasResolved(const QString& alias, const QString& user_id);
    void aliasNotFound(const QString& alias);

private:
    void onFrame(const QByteArray& frame);
    void onDisconnected(const QString& reason);
    void onError(const protocol::Error& error);
    void send(const protocol::Message& message);
    void dropConnection(const QString& reason);

    protocol::KeyPair m_key_pair;
    NetworkClient* m_network;

    QString m_host;
    quint16 m_port = 0;
    QString m_alias;
    bool m_logged_in = false;
    bool m_connecting = false;
    // Set while switching servers: connect to m_host once the old connection is closed
    bool m_reconnect_pending = false;
    // Overrides the transport's reason when we close the connection ourselves
    QString m_drop_reason;
};

#endif  // SERVER_SESSION_H
