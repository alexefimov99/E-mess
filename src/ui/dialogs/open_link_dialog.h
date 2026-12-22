#ifndef OPEN_LINK_DIALOG_H
#define OPEN_LINK_DIALOG_H

#include <QDialog>

class QLabel;
class QLineEdit;
class ServerSession;


class OpenLinkDialog : public QDialog {
    Q_OBJECT
public:
    explicit OpenLinkDialog(ServerSession* session, QWidget* parent = nullptr);

signals:
    void chatRequested(const QString& user_id, const QString& alias);

private:
    void openLink();
    void resolvePendingAlias();

    ServerSession* m_session;

    QLineEdit* m_link;
    QLabel* m_message;
    QString m_pending_alias;
};

#endif  // OPEN_LINK_DIALOG_H
