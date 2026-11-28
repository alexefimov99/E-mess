#include <gtest/gtest.h>
#include <QSignalSpy>
#include <QTest>

#include "../../src/ui/chats/user_message_box.h"

class UserMessageBoxTest : public ::testing::Test {
public:
    UserMessageBox message_box;
    QSignalSpy sent_spy{&message_box, &UserMessageBox::sendMessage};
};

TEST_F(UserMessageBoxTest, EditingKeysWork) {
    QTest::keyClicks(&message_box, "hello");
    QTest::keyClick(&message_box, Qt::Key_Backspace);
    QTest::keyClick(&message_box, Qt::Key_Home);
    QTest::keyClicks(&message_box, ">");

    EXPECT_EQ(message_box.toPlainText(), ">hell");
}

TEST_F(UserMessageBoxTest, Enter_SendsMessageAndClears) {
    QTest::keyClicks(&message_box, "hello");
    QTest::keyClick(&message_box, Qt::Key_Return);

    ASSERT_EQ(sent_spy.count(), 1);
    EXPECT_EQ(sent_spy.at(0).at(0).toString(), "hello");
    EXPECT_TRUE(message_box.toPlainText().isEmpty());
}

TEST_F(UserMessageBoxTest, KeypadEnter_SendsMessage) {
    QTest::keyClicks(&message_box, "hello");
    QTest::keyClick(&message_box, Qt::Key_Enter, Qt::KeypadModifier);

    EXPECT_EQ(sent_spy.count(), 1);
}

TEST_F(UserMessageBoxTest, Enter_DoesNotSendBlankMessage) {
    QTest::keyClick(&message_box, Qt::Key_Return);
    QTest::keyClicks(&message_box, "   ");
    QTest::keyClick(&message_box, Qt::Key_Return);

    EXPECT_EQ(sent_spy.count(), 0);
}

TEST_F(UserMessageBoxTest, ShiftEnter_InsertsLineBreak) {
    QTest::keyClicks(&message_box, "first");
    QTest::keyClick(&message_box, Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClicks(&message_box, "second");

    EXPECT_EQ(message_box.toPlainText(), "first\nsecond");
    EXPECT_EQ(sent_spy.count(), 0);
}

TEST_F(UserMessageBoxTest, CtrlEnter_InsertsLineBreakOnlyAfterText) {
    QTest::keyClick(&message_box, Qt::Key_Return, Qt::ControlModifier);
    EXPECT_TRUE(message_box.toPlainText().isEmpty());

    QTest::keyClicks(&message_box, "first");
    QTest::keyClick(&message_box, Qt::Key_Return, Qt::ControlModifier);
    EXPECT_EQ(message_box.toPlainText(), "first\n");
    EXPECT_EQ(sent_spy.count(), 0);
}
