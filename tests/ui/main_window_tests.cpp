#include <gtest/gtest.h>
#include <QLabel>
#include <QScrollArea>
#include <QTest>

#include "../../src/ui/mainwindow/widget.h"
#include "../../src/ui/dialogs/profile_dialog.h"

namespace {
QStringList g_qt_warnings;

void collectQtWarnings(QtMsgType type, const QMessageLogContext&, const QString& message) {
    if (type == QtWarningMsg) {
        g_qt_warnings << message;
    }
}

void addMessages(ChatsCommon* chat) {
    chat->messageSending("hello");
    chat->messageReceiving("hi");
}

QList<QLabel*> messageLabels(ChatsCommon* chat) {
    return chat->findChild<QScrollArea*>()->widget()->findChildren<QLabel*>();
}
}  // namespace

TEST(MainWindowLayoutTest, NoLayoutWarnings) {
    g_qt_warnings.clear();
    const QtMessageHandler previous_handler = qInstallMessageHandler(collectQtWarnings);
    {
        Widget window;
        window.show();
        addMessages(window.findChild<ChatsCommon*>());
    }
    qInstallMessageHandler(previous_handler);

    const QStringList layout_warnings = g_qt_warnings.filter("QLayout");
    EXPECT_TRUE(layout_warnings.isEmpty()) << layout_warnings.join('\n').toStdString();
}

class MainWindowTest : public ::testing::Test {
public:
    Widget window;
    UserMessageBox* message_box = nullptr;

protected:
    void SetUp() override {
        window.show();
        window.activateWindow();
        ASSERT_TRUE(QTest::qWaitForWindowActive(&window));

        message_box = window.findChild<UserMessageBox*>();
        ASSERT_NE(message_box, nullptr);
        message_box->setFocus();
    }

    void clickUserSettingsIcon() {
        QTest::mouseClick(window.findChild<Sidebar*>("user_settings_sidebar"), Qt::LeftButton);
    }

    bool chatVisible() const {
        return window.findChild<ChatsCommon*>()->isVisible();
    }

    bool settingsClosed() const {
        return QTest::qWaitFor([this] { return window.findChild<UserSettingsWidget*>() == nullptr; });
    }

    bool sidebarsVisible() const {
        const QList<Sidebar*> sidebars = window.findChildren<Sidebar*>();
        return std::ranges::all_of(sidebars, [](const Sidebar* sidebar) { return sidebar->isVisible(); });
    }
};

using MainWindowDeathTest = MainWindowTest;

TEST_F(MainWindowTest, UserSettingsIcon_ShowsSettingsInSameWindow) {
    clickUserSettingsIcon();

    const auto* settings = window.findChild<UserSettingsWidget*>();
    ASSERT_NE(settings, nullptr);
    EXPECT_TRUE(settings->isVisible());
    EXPECT_EQ(settings->window(), &window);
    EXPECT_FALSE(chatVisible());
}

TEST_F(MainWindowTest, UserSettingsIcon_SecondClickReturnsToChat) {
    clickUserSettingsIcon();
    clickUserSettingsIcon();

    EXPECT_TRUE(chatVisible());
    EXPECT_TRUE(settingsClosed());
}

TEST_F(MainWindowTest, Escape_ReturnsFromSettingsToChat) {
    clickUserSettingsIcon();
    QTest::keyClick(window.findChild<UserSettingsWidget*>(), Qt::Key_Escape);

    EXPECT_TRUE(chatVisible());
    EXPECT_TRUE(settingsClosed());
}

TEST_F(MainWindowTest, SidebarIcons_LoadFromResources) {
    for (const Sidebar* sidebar : window.findChildren<Sidebar*>()) {
        const QPushButton* button = sidebar->findChild<QPushButton*>();
        ASSERT_NE(button, nullptr);
        EXPECT_FALSE(button->icon().pixmap(16, 16).isNull());
    }
}

TEST_F(MainWindowTest, MessageLabels_FollowWindowWidth) {
    addMessages(window.findChild<ChatsCommon*>());

    window.resize(1000, 600);
    ASSERT_TRUE(QTest::qWaitFor([this] { return window.width() == 1000; }));

    const QList<QLabel*> labels = messageLabels(window.findChild<ChatsCommon*>());
    ASSERT_FALSE(labels.isEmpty());
    for (const QLabel* label : labels) {
        EXPECT_EQ(label->width(), 1000 - 100 - 30);
    }
}

TEST_F(MainWindowTest, AltInMessageBox_TogglesSidebars) {
    ASSERT_FALSE(sidebarsVisible());

    QTest::keyClick(message_box, Qt::Key_Alt);
    EXPECT_TRUE(sidebarsVisible());

    QTest::keyClick(message_box, Qt::Key_Alt);
    EXPECT_FALSE(sidebarsVisible());
}

TEST_F(MainWindowDeathTest, CtrlQInMessageBox_ExitsApp) {
    EXPECT_EXIT(QTest::keyClick(message_box, Qt::Key_Q, Qt::ControlModifier),
                ::testing::ExitedWithCode(0), "");
}

TEST_F(MainWindowDeathTest, CtrlWInMessageBox_ExitsApp) {
    EXPECT_EXIT(QTest::keyClick(message_box, Qt::Key_W, Qt::ControlModifier),
                ::testing::ExitedWithCode(0), "");
}

TEST_F(MainWindowDeathTest, CtrlQInMainWindow_ExitsApp) {
    window.setFocus();
    EXPECT_EXIT(QTest::keyClick(&window, Qt::Key_Q, Qt::ControlModifier),
                ::testing::ExitedWithCode(0), "");
}
