#include "profile_dialog.h"

#include "../../core/network/server_session.h"

#include "protocol/alias.h"
#include "protocol/invite_link.h"

#include <QClipboard>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>


UserSettingsWidget::UserSettingsWidget(ServerSession* session, QWidget* parent)
    : QWidget(parent)
    , m_session(session) {
    setWindowTitle(tr("Profile"));
    setMinimumWidth(520);

    m_host = new QLineEdit(m_session->host(), this);
    m_host->setObjectName("host");
    m_port = new QSpinBox(this);
    m_port->setObjectName("port");
    m_port->setRange(1, 65535);
    m_port->setValue(m_session->port());
    auto* connect_button = new QPushButton(tr("Connect"), this);
    connect_button->setObjectName("connect");
    m_server_status = new QLabel(this);
    m_server_status->setObjectName("server_status");

    auto* user_id = new QLineEdit(m_session->userId(), this);
    user_id->setObjectName("user_id");
    user_id->setReadOnly(true);

    m_alias = new QLineEdit(m_session->alias(), this);
    m_alias->setObjectName("alias");
    m_alias->setPlaceholderText(tr("e.g. alexander"));
    auto* create_button = new QPushButton(tr("Create link"), this);
    create_button->setObjectName("create_link");

    m_link = new QLineEdit(this);
    m_link->setObjectName("link");
    m_link->setReadOnly(true);
    m_copy = new QPushButton(tr("Copy"), this);
    m_copy->setObjectName("copy");
    m_copy->setEnabled(false);

    m_message = new QLabel(this);
    m_message->setObjectName("message");
    m_message->setWordWrap(true);

    auto* server_row = new QHBoxLayout();
    server_row->addWidget(m_host, 1);
    server_row->addWidget(m_port);
    server_row->addWidget(connect_button);
    auto* alias_row = new QHBoxLayout();
    alias_row->addWidget(m_alias, 1);
    alias_row->addWidget(create_button);
    auto* link_row = new QHBoxLayout();
    link_row->addWidget(m_link, 1);
    link_row->addWidget(m_copy);

    auto* layout = new QFormLayout(this);
    layout->addRow(tr("Server"), server_row);
    layout->addRow(QString(), m_server_status);
    layout->addRow(tr("Your ID"), user_id);
    layout->addRow(tr("Link name"), alias_row);
    layout->addRow(tr("Invite link"), link_row);
    layout->addRow(m_message);

    connect(connect_button, &QPushButton::clicked, this, &UserSettingsWidget::connectToServer);
    connect(create_button, &QPushButton::clicked, this, &UserSettingsWidget::createLink);
    connect(m_alias, &QLineEdit::returnPressed, this, &UserSettingsWidget::createLink);
    connect(m_copy, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(m_link->text());
        m_message->setText(tr("The link is copied"));
    });

    connect(m_session, &ServerSession::loggedIn, this, &UserSettingsWidget::updateServerStatus);
    connect(m_session, &ServerSession::disconnected, this, &UserSettingsWidget::updateServerStatus);
    connect(m_session, &ServerSession::aliasRegistered, this, &UserSettingsWidget::showLink);
    connect(m_session, &ServerSession::aliasRejected, this, [this](const QString&, const QString& reason) {
        m_message->setText(reason);
    });

    updateServerStatus();
    if (!m_session->alias().isEmpty()) {
        showLink(m_session->alias());
    }
}

void UserSettingsWidget::connectToServer() {
    const QString host = m_host->text().trimmed();
    if (host.isEmpty()) {
        m_server_status->setText(tr("Enter the server address"));
        return;
    }

    m_server_status->setText(tr("Connecting..."));
    m_session->connectToServer(host, m_port->value());
}

void UserSettingsWidget::createLink() {
    const std::optional<std::string> alias = protocol::normalizeAlias(m_alias->text().trimmed().toStdString());
    if (!alias) {
        m_message->setText(tr("Use 3-32 latin letters, digits, '_' or '-', starting with a letter"));
        return;
    }

    if (!m_session->registerAlias(QString::fromStdString(*alias))) {
        m_message->setText(tr("Connect to the server first"));
        return;
    }
    m_message->clear();
}

void UserSettingsWidget::showLink(const QString& alias) {
    const protocol::InviteLink link { m_session->host().toStdString(), static_cast<uint16_t>(m_session->port()), alias.toStdString() };
    m_alias->setText(alias);
    m_link->setText(QString::fromStdString(protocol::toString(link)));
    m_copy->setEnabled(true);

    const QHostAddress address(m_session->host());
    if (address.isLoopback() || m_session->host() == "localhost") {
        m_message->setText(tr("The link points to this computer, people on other computers can't open it. "
                              "Connect to the server by its address in the local network to get a link for them."));
    } else {
        m_message->setText(tr("Send the link to whoever you want to talk to"));
    }
}

void UserSettingsWidget::updateServerStatus() {
    m_server_status->setText(m_session->isLoggedIn()
                                 ? tr("Connected to %1:%2").arg(m_session->host()).arg(m_session->port())
                                 : tr("Not connected"));
}
