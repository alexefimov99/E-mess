#include <gtest/gtest.h>
#include <QTest>

#include "../../src/ui/mainwindow/widget.h"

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

    bool sidebarsVisible() const {
        const QList<Sidebar*> sidebars = window.findChildren<Sidebar*>();
        return std::ranges::all_of(sidebars, [](const Sidebar* sidebar) { return sidebar->isVisible(); });
    }
};

using MainWindowDeathTest = MainWindowTest;

TEST_F(MainWindowTest, SidebarIcons_LoadFromResources) {
    for (const Sidebar* sidebar : window.findChildren<Sidebar*>()) {
        const QPushButton* button = sidebar->findChild<QPushButton*>();
        ASSERT_NE(button, nullptr);
        EXPECT_FALSE(button->icon().pixmap(16, 16).isNull());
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
