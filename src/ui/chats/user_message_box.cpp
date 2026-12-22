#include "user_message_box.h"


UserMessageBox::UserMessageBox(QWidget* parent)
    : QTextEdit(parent) {
    setStyleSheet("border-radius: 10px; font-size: 12pt; background: #2c2c2c; color: cyan");
}

UserMessageBox::~UserMessageBox() {

}

void UserMessageBox::keyPressEvent(QKeyEvent* key_event) {
    const int symbol_code = key_event->key();
    if (symbol_code != Qt::Key_Return && symbol_code != Qt::Key_Enter) {
        QTextEdit::keyPressEvent(key_event);
        return;
    }

    const Qt::KeyboardModifiers modifiers = key_event->modifiers() & ~Qt::KeypadModifier;
    if (modifiers == Qt::ShiftModifier) {
        insertPlainText("\n");
        return;
    }

    if (modifiers == Qt::ControlModifier) {
        if (!toPlainText().isEmpty()) {
            insertPlainText("\n");
        }
        return;
    }

    const QString message = toPlainText();
    if (!message.trimmed().isEmpty()) {
        clear();
        emit sendMessage(message);
    }
}
