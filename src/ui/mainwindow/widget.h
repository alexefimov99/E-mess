#ifndef WIDGET_H
#define WIDGET_H

#include "../chats/chats_common.h"
#include "../sidebar/sidebar.h"
#include "../../utils/logger.h"

#include <QWidget>
#include <QGridLayout>
#include <QTimer>
#include <QPropertyAnimation>

#include <optional>

class Settings;
class NotificationManager;
class ServerSession;
class QStackedWidget;
class UserSettingsWidget;


QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget {
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);
    ~Widget();

protected:
    // bool eventFilter(QObject* watched, QEvent* event) override;

private:
    Ui::Widget* ui;
    std::shared_ptr<Logger> m_log;

    QGridLayout* m_main_layout;

    // QPropertyAnimation* m_sidebar_animation;
    Sidebar* m_contact_list_sidebar;
    Sidebar* m_contact_settings_sidebar;
    Sidebar* m_user_settings_sidebar;
    // QTimer* m_auto_hide_timer;

    QStackedWidget* m_pages;
    ChatsCommon* m_common_elements;
    UserSettingsWidget* m_user_settings_widget = nullptr;

    Settings* contact_settings;
    Settings* user_settings;

    NotificationManager* notifier;

    ServerSession* m_session = nullptr;

    struct ChatPeer {
        QString user_id;
        QString name;
    };
    std::optional<ChatPeer> m_peer;

private:
    void createGeneralWidget();

    void initSidebars();
    void initShortcuts();
    void initNetwork();
    void loadData();

    // void updateConnectionStatus();

    void showUserSettingsWidget();
    void showChat();
    void showOpenLinkDialog();

    void startChat(const QString& user_id, const QString& name);
    void updateChatHeader();

    void keyReleaseEvent(QKeyEvent* key_event) override;

private slots:
    void onLoggedIn();
    void onMessageSubmitted(const QString& text);
    void onMessageReceived(const QString& from_user_id, const QString& from_alias, const QString& text);
};
#endif  // WIDGET_H
