#ifndef USER_MESSAGE_BOX_H
#define USER_MESSAGE_BOX_H

#include <QTextEdit>
#include <QKeyEvent>


class UserMessageBox : public QTextEdit {
    Q_OBJECT
public:
    UserMessageBox(QWidget* parent = nullptr);
    ~UserMessageBox();

private:
    void keyPressEvent(QKeyEvent* key_event) override;

signals:
    void sendMessage(const QString& message);
};

#endif  // USER_MESSAGE_BOX_H
