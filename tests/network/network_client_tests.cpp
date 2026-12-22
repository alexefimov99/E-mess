#include <gtest/gtest.h>
#include <QSignalSpy>
#include <QThread>

#include "test_servers.h"
#include "../../src/core/network/network_client.h"

using namespace test_network;


class NetworkClientTest : public ::testing::Test {
public:
    EchoServer server;
    NetworkClient client;
    QSignalSpy connected_spy { &client, &NetworkClient::connected };
    QSignalSpy message_spy { &client, &NetworkClient::messageReceived };
    QSignalSpy disconnected_spy { &client, &NetworkClient::disconnected };
};

TEST_F(NetworkClientTest, ExchangesMessagesWithServer) {
    client.connectToServer("127.0.0.1", server.port());
    ASSERT_TRUE(connected_spy.wait());
    EXPECT_TRUE(client.isConnected());

    EXPECT_TRUE(client.sendMessage("hello"));
    ASSERT_TRUE(message_spy.wait());
    EXPECT_EQ(message_spy.at(0).at(0).toByteArray(), "hello");
}

TEST_F(NetworkClientTest, EmitsSignalsInOwnerThread) {
    std::vector<QThread*> signal_threads;
    const auto remember_thread = [&] { signal_threads.push_back(QThread::currentThread()); };
    QObject::connect(&client, &NetworkClient::connected, remember_thread);
    QObject::connect(&client, &NetworkClient::messageReceived, remember_thread);
    QObject::connect(&client, &NetworkClient::disconnected, remember_thread);

    client.connectToServer("127.0.0.1", server.port());
    ASSERT_TRUE(connected_spy.wait());
    client.sendMessage("hello");
    ASSERT_TRUE(message_spy.wait());
    client.disconnectFromServer();
    ASSERT_TRUE(disconnected_spy.wait());

    ASSERT_EQ(signal_threads.size(), 3u);
    for (QThread* thread : signal_threads) {
        EXPECT_EQ(thread, client.thread());
    }
}

TEST_F(NetworkClientTest, ReportsServerClosingConnection) {
    client.connectToServer("127.0.0.1", server.port());
    ASSERT_TRUE(connected_spy.wait());
    ASSERT_TRUE(server.waitForConnection());

    server.closeConnections();

    ASSERT_TRUE(disconnected_spy.wait());
    EXPECT_FALSE(disconnected_spy.at(0).at(0).toString().isEmpty());
    EXPECT_FALSE(client.isConnected());
}

TEST_F(NetworkClientTest, ReportsRefusedConnection) {
    client.connectToServer("127.0.0.1", closedPort());

    ASSERT_TRUE(disconnected_spy.wait());
    EXPECT_EQ(connected_spy.count(), 0);
}

TEST(NetworkClientLifetimeTest, DestroyedWhileConnected) {
    EchoServer server;
    {
        NetworkClient client;
        QSignalSpy connected_spy(&client, &NetworkClient::connected);
        client.connectToServer("127.0.0.1", server.port());
        ASSERT_TRUE(connected_spy.wait());
        client.sendMessage("hello");
    }

    QCoreApplication::processEvents();
}
