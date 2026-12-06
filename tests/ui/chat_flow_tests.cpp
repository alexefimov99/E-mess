#include <gtest/gtest.h>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTest>

#include "../network/fake_server.h"
#include "../../src/core/network/server_session.h"
#include "../../src/core/settings/settings.h"
#include "../../src/ui/dialogs/open_link_dialog.h"
#include "../../src/ui/mainwindow/widget.h"

using namespace test_network;
using namespace protocol;
using namespace std::chrono_literals;


namespace {
void writeSettings(const std::uint16_t port, const QString& alias) {
    MainSettings settings;
    settings.init();
    settings.setValue("Server.Host", "127.0.0.1");
    settings.setValue("Server.Port", port);
    settings.setValue("Profile.Alias", alias);
    settings.save();
}

std::string utf8(const QString& text) {
    return text.toUtf8().toStdString();
}
}  // namespace

class ChatFlowTest : public ::testing::Test {
public:
    FakeServer server;
    const UserId bob = KeyPair::generate().userId();
    std::unique_ptr<Widget> window;
    ChatsCommon* chat = nullptr;
    UserMessageBox* message_box = nullptr;
    ServerSession* session = nullptr;

protected:
    void TearDown() override {
        window.reset();
        MainSettings settings;
        settings.init();
        settings.resetToDefaults();
    }

    bool openWindow(const QString& alias = {}) {
        writeSettings(server.port(), alias);
        window = std::make_unique<Widget>();
        window->show();
        chat = window->findChild<ChatsCommon*>();
        message_box = window->findChild<UserMessageBox*>();
        session = window->findChild<ServerSession*>();
        return chat && message_box && session
            && QTest::qWaitFor([this] { return session->isLoggedIn(); })
            && popAs<Auth>(server.received).has_value();
    }

    QString header() const {
        return chat->findChild<QLabel*>("header")->text();
    }

    QStringList messages() const {
        QStringList texts;
        for (const QLabel* label : chat->findChild<QScrollArea*>()->widget()->findChildren<QLabel*>()) {
            texts << label->text();
        }
        return texts;
    }

    // QTest::keyClicks() can only type Latin-1, so the text is inserted and only Enter is a key press
    void type(const QString& text) {
        message_box->insertPlainText(text);
        QTest::keyClick(message_box, Qt::Key_Return);
    }

    OpenLinkDialog* openInviteLink(const QString& link) {
        QTest::keyClick(message_box, Qt::Key_Alt);
        QTest::mouseClick(window->findChild<Sidebar*>("contacts_sidebar"), Qt::LeftButton);
        auto* dialog = window->findChild<OpenLinkDialog*>();
        if (dialog) {
            dialog->findChild<QLineEdit*>("link")->setText(link);
            dialog->findChild<QPushButton*>("open")->click();
        }
        return dialog;
    }
};

TEST_F(ChatFlowTest, MessageWithoutChatStaysInInputBox) {
    ASSERT_TRUE(openWindow());

    type("hello");

    EXPECT_EQ(message_box->toPlainText(), "hello");
    EXPECT_TRUE(header().contains("invite link"));
    EXPECT_FALSE(server.received.pop(100ms));
}

TEST_F(ChatFlowTest, ChatsWithOwnerOfInviteLink) {
    ASSERT_TRUE(openWindow());

    ASSERT_TRUE(openInviteLink(QString("emess://127.0.0.1:%1/Bob").arg(server.port())));
    EXPECT_EQ(popAs<ResolveAlias>(server.received), ResolveAlias { "bob" });
    server.send(AliasResolved { "bob", bob });
    ASSERT_TRUE(QTest::qWaitFor([this] { return header() == "Chat with bob"; }));

    type("Привет, Боб");
    EXPECT_EQ(popAs<Send>(server.received), (Send { bob, utf8("Привет, Боб") }));
    EXPECT_TRUE(messages().contains("Привет, Боб"));
    EXPECT_TRUE(message_box->toPlainText().isEmpty());

    server.send(Deliver { bob, "bob", utf8("Привет!") });
    EXPECT_TRUE(QTest::qWaitFor([this] { return messages().contains("Привет!"); }));
}

TEST_F(ChatFlowTest, IncomingMessageStartsChat) {
    ASSERT_TRUE(openWindow());

    server.send(Deliver { bob, "bob", "hi" });
    ASSERT_TRUE(QTest::qWaitFor([this] { return messages().contains("hi"); }));
    EXPECT_EQ(header(), "Chat with bob");

    type("hello, Bob");
    EXPECT_EQ(popAs<Send>(server.received), (Send { bob, "hello, Bob" }));
}

TEST_F(ChatFlowTest, ShowsNameOfSomeoneElseWritingDuringChat) {
    ASSERT_TRUE(openWindow());
    server.send(Deliver { bob, "bob", "hi" });
    ASSERT_TRUE(QTest::qWaitFor([this] { return header() == "Chat with bob"; }));

    server.send(Deliver { KeyPair::generate().userId(), "carol", "hey" });

    EXPECT_TRUE(QTest::qWaitFor([this] { return messages().contains("carol: hey"); }));
    EXPECT_EQ(header(), "Chat with bob");
}

TEST_F(ChatFlowTest, ReportsOfflinePeer) {
    ASSERT_TRUE(openWindow());
    server.send(Deliver { bob, "bob", "hi" });
    ASSERT_TRUE(QTest::qWaitFor([this] { return header() == "Chat with bob"; }));

    server.send(Error { ErrorCode::RECIPIENT_OFFLINE, toText(bob) });

    EXPECT_TRUE(QTest::qWaitFor([this] { return header().contains("offline"); }));
}

TEST_F(ChatFlowTest, TakesSavedNameAgainAfterLogin) {
    ASSERT_TRUE(openWindow("alice"));

    EXPECT_EQ(popAs<RegisterAlias>(server.received), RegisterAlias { "alice" });
}

TEST_F(ChatFlowTest, TakesServerAddressFromEnvironment) {
    writeSettings(1, {});
    qputenv("EMESS_SERVER_HOST", "127.0.0.1");
    qputenv("EMESS_SERVER_PORT", QByteArray::number(server.port()));
    window = std::make_unique<Widget>();
    qunsetenv("EMESS_SERVER_HOST");
    qunsetenv("EMESS_SERVER_PORT");

    session = window->findChild<ServerSession*>();
    ASSERT_TRUE(session);
    EXPECT_TRUE(QTest::qWaitFor([this] { return session->isLoggedIn(); }));
    EXPECT_EQ(session->port(), server.port());
}
