#include "widget.h"
#include "./ui_widget.h"

#include "../../core/notifications/notification_manager.h"
#include "../../core/settings/settings.h"
#include "../../utils/own_utils.h"
#include "../../core/identity/identity_storage.h"
#include "../../core/network/server_session.h"
#include "../dialogs/open_link_dialog.h"
#include "../dialogs/profile_dialog.h"

#include <QMouseEvent>
#include <QShortcut>
#include <QStackedWidget>


Widget::Widget(QWidget *parent)
               : QWidget(parent)
               , ui(new Ui::Widget)
               , m_log(Logger::getInstance()) {
    ui->setupUi(this);
    m_log->info("Launch app");
    setWindowTitle("E-mess");

    m_main_layout = new QGridLayout(this);

    createGeneralWidget();
    initSidebars();
    initShortcuts();
    loadData();
    initNetwork();

    m_main_layout->addWidget(m_pages);

    notifier = new NotificationManager(this);
}

Widget::~Widget() {
    delete ui;
}

// bool Widget::eventFilter(QObject* watched, QEvent* event) {
//     if (event->type() == QEvent::MouseMove) {
//         auto mouse_event = static_cast<QMouseEvent*>(event);
//         int x = mouse_event->pos().x();

//         if (x < 25) {
//             // showSidebar();
//             // Utils::showSidebars(m_companion_sidebar, m_sidebar_animation);
//         }
//     }

//     return QWidget::eventFilter(watched, event);
// }

void Widget::createGeneralWidget() {
    m_pages = new QStackedWidget(this);
    m_common_elements = new ChatsCommon(m_pages);
    m_pages->addWidget(m_common_elements);
}

void Widget::initSidebars() {
    // m_auto_hide_timer = new QTimer(this);
    // m_auto_hide_timer->setSingleShot(true);
    // connect(m_auto_hide_timer, &QTimer::timeout, this, &Widget::hideSidebar);

    // setMouseTracking(true);
    // installEventFilter(this);
    QHBoxLayout* sidebars_layout = new QHBoxLayout();

    m_contact_list_sidebar = new Sidebar(this, Sidebar::SidebarType::CONTACTS);
    m_contact_settings_sidebar = new Sidebar(this, Sidebar::SidebarType::CONTACTS_SETTINGS);
    m_user_settings_sidebar = new Sidebar(this, Sidebar::SidebarType::USER_SETTINGS);
    m_contact_list_sidebar->setObjectName("contacts_sidebar");
    m_contact_settings_sidebar->setObjectName("contact_settings_sidebar");
    m_user_settings_sidebar->setObjectName("user_settings_sidebar");
    sidebars_layout->addWidget(m_contact_list_sidebar, 0, Qt::AlignLeft);
    sidebars_layout->addWidget(m_contact_settings_sidebar, 0, Qt::AlignLeft);
    sidebars_layout->addStretch(0);
    sidebars_layout->addWidget(m_user_settings_sidebar, 0, Qt::AlignRight);
    m_main_layout->addLayout(sidebars_layout, 0, 0);
}

void Widget::initShortcuts() {
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this, &Utils::exitFromApp, Qt::ApplicationShortcut);
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_W), this, &Utils::closeWindow);
}

void Widget::loadData() {
    // loadSettings();
    // contact_settings = new ContactSettings();
    user_settings = new MainSettings();
    user_settings->init();

    // auto us = dynamic_cast<MainSettings*>(user_settings);
    // QSize window_size = us->getWindowSize();

    // loadChatsHistory();
}

void Widget::initNetwork() {
    const auto identity = loadOrCreateIdentity(Utils::getPath("settings") / "identity.key");
    if (!identity) {
        m_log->error(identity.error());
        m_common_elements->setHeaderText(QString::fromStdString(identity.error()));
        return;
    }

    m_session = new ServerSession(*identity, this);
    m_log->info("User id: ", m_session->userId().toStdString());

    connect(m_session, &ServerSession::loggedIn, this, &Widget::onLoggedIn);
    connect(m_session, &ServerSession::disconnected, this, [this](const QString& reason) {
        m_log->warning("Disconnected from server: ", reason.toStdString());
        updateChatHeader();
    });
    connect(m_session, &ServerSession::messageReceived, this, &Widget::onMessageReceived);
    connect(m_session, &ServerSession::messageNotDelivered, this, [this] {
        m_common_elements->setHeaderText(tr("%1 is offline, the message was not delivered")
                                             .arg(m_peer ? m_peer->name : tr("The recipient")));
    });
    connect(m_session, &ServerSession::aliasRegistered, this, [this](const QString& alias) {
        user_settings->setValue("Profile.Alias", alias);
        user_settings->save();
    });
    connect(m_session, &ServerSession::aliasRejected, this, [this](const QString& alias, const QString& reason) {
        m_log->warning("The server rejected the name ", alias.toStdString(), ": ", reason.toStdString());
    });

    connect(m_common_elements, &ChatsCommon::messageSubmitted, this, &Widget::onMessageSubmitted);
    connect(m_user_settings_sidebar, &Sidebar::clicked, this, &Widget::showUserSettingsWidget);
    connect(m_contact_list_sidebar, &Sidebar::clicked, this, &Widget::showOpenLinkDialog);

    QString host = user_settings->getValue("Server.Host").toString();
    int port = user_settings->getValue("Server.Port").toInt();
    // E.g. in Docker, where the server is a neighbour container, not 127.0.0.1
    if (qEnvironmentVariableIsSet("EMESS_SERVER_HOST")) {
        host = qEnvironmentVariable("EMESS_SERVER_HOST");
    }
    if (qEnvironmentVariableIsSet("EMESS_SERVER_PORT")) {
        port = qEnvironmentVariableIntValue("EMESS_SERVER_PORT");
    }
    m_session->connectToServer(host, port);
    updateChatHeader();
}

void Widget::showUserSettingsWidget() {
    if (!m_session) {
        return;
    }

    if (m_user_settings_widget) {
        showChat();
        return;
    }

    m_user_settings_widget = new UserSettingsWidget(m_session, m_pages);
    m_pages->addWidget(m_user_settings_widget);
    m_pages->setCurrentWidget(m_user_settings_widget);
}

void Widget::showChat() {
    if (m_user_settings_widget) {
        m_pages->removeWidget(m_user_settings_widget);
        m_user_settings_widget->deleteLater();
        m_user_settings_widget = nullptr;
    }
    m_pages->setCurrentWidget(m_common_elements);
}

void Widget::showOpenLinkDialog() {
    if (!m_session) {
        return;
    }

    auto* dialog = new OpenLinkDialog(m_session, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &OpenLinkDialog::chatRequested, this, &Widget::startChat);
    dialog->open();
}

void Widget::startChat(const QString& user_id, const QString& name) {
    m_peer = ChatPeer { user_id, name };
    showChat();
    updateChatHeader();
}

void Widget::updateChatHeader() {
    if (!m_session) {
        return;
    }

    if (!m_session->isLoggedIn()) {
        m_common_elements->setHeaderText(tr("Not connected to the server %1:%2")
                                             .arg(m_session->host()).arg(m_session->port()));
    } else if (!m_peer) {
        m_common_elements->setHeaderText(tr("To start a chat, open an invite link: press Alt and click the contacts icon"));
    } else {
        m_common_elements->setHeaderText(tr("Chat with %1").arg(m_peer->name));
    }
}

void Widget::onLoggedIn() {
    m_log->info("Logged in to ", m_session->host().toStdString(), ":", m_session->port());
    user_settings->setValue("Server.Host", m_session->host());
    user_settings->setValue("Server.Port", m_session->port());
    user_settings->save();

    // The server keeps names only in memory for now, so take ours again after every login
    const QString alias = user_settings->getValue("Profile.Alias").toString();
    if (!alias.isEmpty()) {
        m_session->registerAlias(alias);
    }
    updateChatHeader();
}

void Widget::onMessageSubmitted(const QString& text) {
    if (!m_peer || !m_session || !m_session->sendMessage(m_peer->user_id, text)) {
        m_common_elements->setDraft(text);
        updateChatHeader();
        return;
    }
    m_common_elements->messageSending(text);
}

void Widget::onMessageReceived(const QString& from_user_id, const QString& from_alias, const QString& text) {
    const QString name = from_alias.isEmpty() ? from_user_id.left(8) : from_alias;
    if (!m_peer) {
        startChat(from_user_id, name);
    }

    if (m_peer->user_id == from_user_id) {
        m_common_elements->messageReceiving(text);
    } else {
        // There is only one chat until the contact list appears, so other people's messages get a name
        m_common_elements->messageReceiving(name + ": " + text);
    }
}

void Widget::keyReleaseEvent(QKeyEvent* key_event) {
    const int symbol_code = key_event->key();
    if (symbol_code == Qt::Key_Alt) {
        if (m_contact_list_sidebar->isVisible()) {
            Utils::hideSidebars(this);
        } else {
            Utils::showSidebars(this);
        }

        return;
    }

    if (symbol_code == Qt::Key_Escape) {
        showChat();
    }
}
