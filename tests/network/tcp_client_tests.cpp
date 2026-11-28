#include <gtest/gtest.h>

#include "test_servers.h"
#include "../../src/core/network/tcp_client.h"

using namespace std::chrono_literals;
using namespace test_network;


class TcpClientTest : public ::testing::Test {
public:
    EventQueue<bool> connected;
    EventQueue<std::string> messages;
    EventQueue<std::string> disconnected;

    // Declared after the queues: destroyed first, so callbacks never see dead queues
    TcpClient client { {
        .on_connected    = [this] { connected.push(true); },
        .on_message      = [this](std::string message) { messages.push(std::move(message)); },
        .on_disconnected = [this](const std::string& reason) { disconnected.push(reason); },
    } };

    void connectTo(const std::uint16_t port) {
        client.connect("127.0.0.1", port);
        ASSERT_TRUE(connected.pop());
    }
};

TEST_F(TcpClientTest, ExchangesMessagesWithServer) {
    EchoServer server;
    connectTo(server.port());
    EXPECT_TRUE(client.isConnected());

    EXPECT_TRUE(client.send("hello"));
    EXPECT_EQ(messages.pop(), "hello");
}

TEST_F(TcpClientTest, SendsEmptyMessage) {
    EchoServer server;
    connectTo(server.port());

    EXPECT_TRUE(client.send(""));
    EXPECT_EQ(messages.pop(), "");
}

TEST_F(TcpClientTest, KeepsMessageOrder) {
    EchoServer server;
    connectTo(server.port());

    constexpr int COUNT = 200;
    for (int i = 0; i < COUNT; ++i) {
        ASSERT_TRUE(client.send("message " + std::to_string(i)));
    }
    for (int i = 0; i < COUNT; ++i) {
        ASSERT_EQ(messages.pop(), "message " + std::to_string(i));
    }
}

TEST_F(TcpClientTest, SendsMessageOfMaxSize) {
    EchoServer server;
    connectTo(server.port());

    const std::string message(TcpConnection::MAX_MESSAGE_SIZE, 'x');
    EXPECT_TRUE(client.send(message));
    EXPECT_EQ(messages.pop(), message);
}

TEST_F(TcpClientTest, Send_FailsForTooLargeMessage) {
    EchoServer server;
    connectTo(server.port());

    EXPECT_FALSE(client.send(std::string(TcpConnection::MAX_MESSAGE_SIZE + 1, 'x')));
}

TEST_F(TcpClientTest, Send_FailsWithoutConnection) {
    EXPECT_FALSE(client.isConnected());
    EXPECT_FALSE(client.send("hello"));
}

TEST_F(TcpClientTest, AssemblesFrameArrivingInPieces) {
    RawServer server;
    client.connect("127.0.0.1", server.port());
    server.accept();
    ASSERT_TRUE(connected.pop());

    for (const char byte : frame("hello")) {
        server.write(std::string(1, byte));
        std::this_thread::sleep_for(5ms);
    }

    EXPECT_EQ(messages.pop(), "hello");
    EXPECT_FALSE(messages.pop(50ms));
}

TEST_F(TcpClientTest, SplitsFramesArrivingTogether) {
    RawServer server;
    client.connect("127.0.0.1", server.port());
    server.accept();
    ASSERT_TRUE(connected.pop());

    server.write(frame("first") + frame("second"));

    EXPECT_EQ(messages.pop(), "first");
    EXPECT_EQ(messages.pop(), "second");
}

TEST_F(TcpClientTest, DisconnectsOnTooLargeFrame) {
    RawServer server;
    client.connect("127.0.0.1", server.port());
    server.accept();
    ASSERT_TRUE(connected.pop());

    server.write(std::string { '\x7f', '\xff', '\xff', '\xff' });

    EXPECT_TRUE(disconnected.pop());
    EXPECT_FALSE(client.isConnected());
    EXPECT_FALSE(messages.pop(0ms));
}

TEST_F(TcpClientTest, ReportsServerClosingConnection) {
    EchoServer server;
    connectTo(server.port());
    ASSERT_TRUE(server.waitForConnection());

    server.closeConnections();

    EXPECT_TRUE(disconnected.pop());
    EXPECT_FALSE(client.isConnected());
}

TEST_F(TcpClientTest, ReportsRefusedConnection) {
    client.connect("127.0.0.1", closedPort());

    EXPECT_TRUE(disconnected.pop());
    EXPECT_FALSE(connected.pop(0ms));
    EXPECT_FALSE(client.isConnected());
}

TEST_F(TcpClientTest, ReportsUnknownHost) {
    client.connect("host.invalid", 12345);

    EXPECT_TRUE(disconnected.pop());
    EXPECT_FALSE(connected.pop(0ms));
}

TEST_F(TcpClientTest, Disconnect_ClosesConnection) {
    EchoServer server;
    connectTo(server.port());

    client.disconnect();

    EXPECT_EQ(disconnected.pop(), "Disconnected by client");
    EXPECT_FALSE(client.isConnected());
}

TEST_F(TcpClientTest, ReconnectsAfterDisconnect) {
    EchoServer server;
    connectTo(server.port());
    client.disconnect();
    ASSERT_TRUE(disconnected.pop());

    connectTo(server.port());
    EXPECT_TRUE(client.send("again"));
    EXPECT_EQ(messages.pop(), "again");
}

TEST_F(TcpClientTest, Connect_IsIgnoredWhileConnected) {
    EchoServer server;
    connectTo(server.port());

    client.connect("127.0.0.1", server.port());

    EXPECT_FALSE(connected.pop(100ms));
    EXPECT_FALSE(disconnected.pop(0ms));
    EXPECT_TRUE(client.isConnected());
}
