#include "widget.h"
#include "./ui_widget.h"

#include "../../core/notifications/notification_manager.h"
#include "../../core/settings/settings.h"
#include "../../utils/own_utils.h"
#include "../../core/network/network_client.h"

#include <QMouseEvent>
#include <QShortcut>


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

    m_main_layout->addWidget(m_common_elements);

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
    m_common_elements = new ChatsCommon(this);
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
    m_network = new NetworkClient(this);
    connect(m_network, &NetworkClient::connected, this, [this] {
        m_log->info("Connected to server");
    });
    connect(m_network, &NetworkClient::messageReceived, this, &Widget::onMessageReceived);
    connect(m_network, &NetworkClient::disconnected, this, [this](const QString& reason) {
        m_log->warning("Disconnected from server: ", reason.toStdString());
    });

    // TODO: Take relay servers from the settings
    m_network->connectToServer("127.0.0.1", 12345);
}

void Widget::onMessageReceived(const QByteArray& data) {
    m_log->info("Received data: ", data.toStdString());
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
}
