#include <gtest/gtest.h>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTest>

#include "../network/fake_server.h"
#include "../../src/core/network/server_session.h"
#include "../../src/ui/dialogs/open_link_dialog.h"
#include "../../src/ui/dialogs/profile_dialog.h"

using namespace test_network;
using namespace protocol;
using namespace std::chrono_literals;


class DialogTest : public ::testing::Test {
public:
    FakeServer server;
    ServerSession session { KeyPair::generate() };

    bool logIn() {
        QSignalSpy logged_in_spy(&session, &ServerSession::loggedIn);
        session.connectToServer("127.0.0.1", server.port());
        return logged_in_spy.wait() && popAs<Auth>(server.received).has_value();
    }

    QString link(const QString& alias) const {
        return QString("emess://127.0.0.1:%1/%2").arg(server.port()).arg(alias);
    }
};

TEST_F(DialogTest, Profile_ShowsUserId) {
    UserSettingsWidget widget(&session);

    EXPECT_EQ(widget.findChild<QLineEdit*>("user_id")->text(), session.userId());
}

TEST_F(DialogTest, Profile_CreatesInviteLink) {
    ASSERT_TRUE(logIn());
    UserSettingsWidget widget(&session);

    widget.findChild<QLineEdit*>("alias")->setText("Alice");
    widget.findChild<QPushButton*>("create_link")->click();
    EXPECT_EQ(popAs<RegisterAlias>(server.received), RegisterAlias { "alice" });
    server.send(AliasRegistered { "alice" });

    auto* link_edit = widget.findChild<QLineEdit*>("link");
    ASSERT_TRUE(QTest::qWaitFor([&] { return !link_edit->text().isEmpty(); }));
    EXPECT_EQ(link_edit->text(), link("alice"));
    EXPECT_TRUE(widget.findChild<QPushButton*>("copy")->isEnabled());
    EXPECT_TRUE(widget.findChild<QLabel*>("message")->text().contains("this computer"));
}

TEST_F(DialogTest, Profile_RejectsInvalidName) {
    ASSERT_TRUE(logIn());
    UserSettingsWidget widget(&session);

    widget.findChild<QLineEdit*>("alias")->setText("1abc");
    widget.findChild<QPushButton*>("create_link")->click();

    EXPECT_TRUE(widget.findChild<QLabel*>("message")->text().contains("letters"));
    EXPECT_FALSE(server.received.pop(100ms));
}

TEST_F(DialogTest, Profile_NeedsConnectionToCreateLink) {
    UserSettingsWidget widget(&session);

    widget.findChild<QLineEdit*>("alias")->setText("alice");
    widget.findChild<QPushButton*>("create_link")->click();

    EXPECT_TRUE(widget.findChild<QLabel*>("message")->text().contains("Connect to the server"));
}

TEST_F(DialogTest, Profile_ShowsWhyServerRejectedName) {
    ASSERT_TRUE(logIn());
    UserSettingsWidget widget(&session);

    server.send(Error { ErrorCode::ALIAS_TAKEN, "alice" });

    EXPECT_TRUE(QTest::qWaitFor([&] {
        return widget.findChild<QLabel*>("message")->text().contains("already taken");
    }));
}

TEST_F(DialogTest, Profile_ConnectsToEnteredServer) {
    ASSERT_TRUE(logIn());
    FakeServer other_server;
    UserSettingsWidget widget(&session);

    widget.findChild<QLineEdit*>("host")->setText("127.0.0.1");
    widget.findChild<QSpinBox*>("port")->setValue(other_server.port());
    widget.findChild<QPushButton*>("connect")->click();

    ASSERT_TRUE(QTest::qWaitFor([&] { return session.isLoggedIn() && session.port() == other_server.port(); }));
    EXPECT_TRUE(widget.findChild<QLabel*>("server_status")->text().contains("Connected"));
}

TEST_F(DialogTest, OpenLink_RejectsWhatIsNotLink) {
    ASSERT_TRUE(logIn());
    OpenLinkDialog dialog(&session);

    dialog.findChild<QLineEdit*>("link")->setText("hello");
    dialog.findChild<QPushButton*>("open")->click();

    EXPECT_TRUE(dialog.findChild<QLabel*>("message")->text().contains("not an invite link"));
    EXPECT_FALSE(server.received.pop(100ms));
}

TEST_F(DialogTest, OpenLink_StartsChatWithLinkOwner) {
    ASSERT_TRUE(logIn());
    OpenLinkDialog dialog(&session);
    QSignalSpy chat_spy(&dialog, &OpenLinkDialog::chatRequested);
    const UserId bob = KeyPair::generate().userId();

    dialog.findChild<QLineEdit*>("link")->setText(link("Bob"));
    dialog.findChild<QPushButton*>("open")->click();
    EXPECT_EQ(popAs<ResolveAlias>(server.received), ResolveAlias { "bob" });
    server.send(AliasResolved { "bob", bob });

    ASSERT_TRUE(chat_spy.wait());
    EXPECT_EQ(chat_spy.at(0).at(0).toString(), QString::fromStdString(toText(bob)));
    EXPECT_EQ(chat_spy.at(0).at(1).toString(), "bob");
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
}

TEST_F(DialogTest, OpenLink_ReportsUnknownName) {
    ASSERT_TRUE(logIn());
    OpenLinkDialog dialog(&session);

    dialog.findChild<QLineEdit*>("link")->setText(link("bob"));
    dialog.findChild<QPushButton*>("open")->click();
    ASSERT_TRUE(popAs<ResolveAlias>(server.received));
    server.send(Error { ErrorCode::ALIAS_NOT_FOUND, "bob" });

    EXPECT_TRUE(QTest::qWaitFor([&] {
        return dialog.findChild<QLabel*>("message")->text().contains("Nobody uses");
    }));
}

TEST_F(DialogTest, OpenLink_SwitchesToServerFromLink) {
    ASSERT_TRUE(logIn());
    FakeServer other_server;
    OpenLinkDialog dialog(&session);

    dialog.findChild<QLineEdit*>("link")->setText(QString("emess://127.0.0.1:%1/bob").arg(other_server.port()));
    dialog.findChild<QPushButton*>("open")->click();

    ASSERT_TRUE(QTest::qWaitFor([&] { return session.isLoggedIn() && session.port() == other_server.port(); }));
    EXPECT_TRUE(popAs<Auth>(other_server.received));
    EXPECT_EQ(popAs<ResolveAlias>(other_server.received), ResolveAlias { "bob" });
}
