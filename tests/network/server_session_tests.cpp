#include <gtest/gtest.h>
#include <QSignalSpy>

#include "fake_server.h"
#include "../../src/core/network/server_session.h"

using namespace test_network;
using namespace protocol;


class ServerSessionTest : public ::testing::Test {
public:
    FakeServer server;
    KeyPair key_pair = KeyPair::generate();
    ServerSession session { key_pair };
    QSignalSpy logged_in_spy { &session, &ServerSession::loggedIn };
    QSignalSpy disconnected_spy { &session, &ServerSession::disconnected };

    bool logIn() {
        session.connectToServer("127.0.0.1", server.port());
        return logged_in_spy.wait() && popAs<Auth>(server.received).has_value();
    }
};

TEST_F(ServerSessionTest, LogsInBySigningChallenge) {
    session.connectToServer("127.0.0.1", server.port());

    ASSERT_TRUE(logged_in_spy.wait());
    EXPECT_TRUE(session.isLoggedIn());
    const std::optional<Auth> auth = popAs<Auth>(server.received);
    ASSERT_TRUE(auth);
    EXPECT_EQ(auth->user_id, key_pair.userId());
    EXPECT_EQ(session.userId(), QString::fromStdString(toText(key_pair.userId())));
}

TEST_F(ServerSessionTest, RefusesServerWithOtherProtocolVersion) {
    FakeServer future_server(PROTOCOL_VERSION + 1);

    session.connectToServer("127.0.0.1", future_server.port());

    ASSERT_TRUE(disconnected_spy.wait());
    EXPECT_TRUE(disconnected_spy.at(0).at(0).toString().contains("version"));
    EXPECT_EQ(logged_in_spy.count(), 0);
}

TEST_F(ServerSessionTest, SendsTextMessage) {
    ASSERT_TRUE(logIn());
    const UserId bob = KeyPair::generate().userId();

    EXPECT_TRUE(session.sendMessage(QString::fromStdString(toText(bob)), "Привет, Боб"));

    EXPECT_EQ(popAs<Send>(server.received), (Send { bob, QString("Привет, Боб").toUtf8().toStdString() }));
}

TEST_F(ServerSessionTest, SendMessage_FailsWithoutLogin) {
    EXPECT_FALSE(session.sendMessage(QString::fromStdString(toText(KeyPair::generate().userId())), "hi"));
}

TEST_F(ServerSessionTest, SendMessage_FailsForBrokenId) {
    ASSERT_TRUE(logIn());

    EXPECT_FALSE(session.sendMessage("not an id", "hi"));
}

TEST_F(ServerSessionTest, EmitsReceivedMessage) {
    ASSERT_TRUE(logIn());
    QSignalSpy message_spy(&session, &ServerSession::messageReceived);
    const UserId bob = KeyPair::generate().userId();

    server.send(Deliver { bob, "bob", QString("Привет").toUtf8().toStdString() });

    ASSERT_TRUE(message_spy.wait());
    EXPECT_EQ(message_spy.at(0).at(0).toString(), QString::fromStdString(toText(bob)));
    EXPECT_EQ(message_spy.at(0).at(1).toString(), "bob");
    EXPECT_EQ(message_spy.at(0).at(2).toString(), "Привет");
}

TEST_F(ServerSessionTest, ReportsUndeliveredMessage) {
    ASSERT_TRUE(logIn());
    QSignalSpy not_delivered_spy(&session, &ServerSession::messageNotDelivered);
    const std::string bob = toText(KeyPair::generate().userId());

    server.send(Error { ErrorCode::RECIPIENT_OFFLINE, bob });

    ASSERT_TRUE(not_delivered_spy.wait());
    EXPECT_EQ(not_delivered_spy.at(0).at(0).toString(), QString::fromStdString(bob));
}

TEST_F(ServerSessionTest, RegistersAlias) {
    ASSERT_TRUE(logIn());
    QSignalSpy registered_spy(&session, &ServerSession::aliasRegistered);

    EXPECT_TRUE(session.registerAlias("alice"));
    EXPECT_EQ(popAs<RegisterAlias>(server.received), RegisterAlias { "alice" });
    server.send(AliasRegistered { "alice" });

    ASSERT_TRUE(registered_spy.wait());
    EXPECT_EQ(registered_spy.at(0).at(0).toString(), "alice");
    EXPECT_EQ(session.alias(), "alice");
}

TEST_F(ServerSessionTest, ReportsRejectedAlias) {
    ASSERT_TRUE(logIn());
    QSignalSpy rejected_spy(&session, &ServerSession::aliasRejected);

    server.send(Error { ErrorCode::ALIAS_TAKEN, "alice" });

    ASSERT_TRUE(rejected_spy.wait());
    EXPECT_EQ(rejected_spy.at(0).at(0).toString(), "alice");
    EXPECT_FALSE(rejected_spy.at(0).at(1).toString().isEmpty());
}

TEST_F(ServerSessionTest, ResolvesAlias) {
    ASSERT_TRUE(logIn());
    QSignalSpy resolved_spy(&session, &ServerSession::aliasResolved);
    QSignalSpy not_found_spy(&session, &ServerSession::aliasNotFound);
    const UserId bob = KeyPair::generate().userId();

    EXPECT_TRUE(session.resolveAlias("bob"));
    EXPECT_EQ(popAs<ResolveAlias>(server.received), ResolveAlias { "bob" });
    server.send(AliasResolved { "bob", bob });
    server.send(Error { ErrorCode::ALIAS_NOT_FOUND, "carol" });

    ASSERT_TRUE(resolved_spy.wait());
    EXPECT_EQ(resolved_spy.at(0).at(0).toString(), "bob");
    EXPECT_EQ(resolved_spy.at(0).at(1).toString(), QString::fromStdString(toText(bob)));
    ASSERT_TRUE(not_found_spy.count() == 1 || not_found_spy.wait());
    EXPECT_EQ(not_found_spy.at(0).at(0).toString(), "carol");
}

TEST_F(ServerSessionTest, RequestsFailWithoutLogin) {
    EXPECT_FALSE(session.registerAlias("alice"));
    EXPECT_FALSE(session.resolveAlias("bob"));
}

TEST_F(ServerSessionTest, SwitchesToAnotherServer) {
    ASSERT_TRUE(logIn());
    FakeServer other_server;

    session.connectToServer("127.0.0.1", other_server.port());

    ASSERT_TRUE(logged_in_spy.wait());
    EXPECT_EQ(logged_in_spy.count(), 2);
    EXPECT_EQ(disconnected_spy.count(), 1);
    EXPECT_EQ(session.port(), other_server.port());
    EXPECT_TRUE(popAs<Auth>(other_server.received));
}

TEST_F(ServerSessionTest, IsLoggedOutWhileSwitchingServers) {
    ASSERT_TRUE(logIn());
    FakeServer other_server;

    session.connectToServer("127.0.0.1", other_server.port());

    EXPECT_FALSE(session.isLoggedIn());
    EXPECT_FALSE(session.sendMessage(QString::fromStdString(toText(KeyPair::generate().userId())), "hi"));
    EXPECT_FALSE(session.resolveAlias("bob"));
}

TEST_F(ServerSessionTest, ForgetsLoginAndAliasAfterDisconnect) {
    ASSERT_TRUE(logIn());
    session.registerAlias("alice");
    server.send(AliasRegistered { "alice" });
    QSignalSpy registered_spy(&session, &ServerSession::aliasRegistered);
    ASSERT_TRUE(registered_spy.wait());

    server.closeConnection();

    ASSERT_TRUE(disconnected_spy.wait());
    EXPECT_FALSE(session.isLoggedIn());
    EXPECT_TRUE(session.alias().isEmpty());
}
