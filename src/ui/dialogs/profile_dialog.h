#ifndef PROFILE_DIALOG_H
#define PROFILE_DIALOG_H

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class ServerSession;


class UserSettingsWidget : public QWidget {
    Q_OBJECT
public:
    explicit UserSettingsWidget(ServerSession* session, QWidget* parent = nullptr);

private:
    void connectToServer();
    void createLink();
    void showLink(const QString& alias);
    void updateServerStatus();

    ServerSession* m_session;

    QLineEdit* m_host;
    QSpinBox* m_port;
    QLabel* m_server_status;
    QLineEdit* m_alias;
    QLineEdit* m_link;
    QPushButton* m_copy;
    QLabel* m_message;
};

#endif  // PROFILE_DIALOG_H
