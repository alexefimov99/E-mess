#include "open_link_dialog.h"

#include "../../core/network/server_session.h"

#include "protocol/invite_link.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>


OpenLinkDialog::OpenLinkDialog(ServerSession* session, QWidget* parent)
    : QDialog(parent)
    , m_session(session) {
    setWindowTitle(tr("Open an invite link"));
    setMinimumWidth(480);

    m_link = new QLineEdit(this);
    m_link->setObjectName("link");
    m_link->setPlaceholderText("emess://192.168.1.5:12345/alexander");
    auto* open_button = new QPushButton(tr("Open"), this);
    open_button->setObjectName("open");
    m_message = new QLabel(this);
    m_message->setObjectName("message");
    m_message->setWordWrap(true);

    auto* link_row = new QHBoxLayout();
    link_row->addWidget(m_link, 1);
    link_row->addWidget(open_button);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(link_row);
    layout->addWidget(m_message);

    connect(open_button, &QPushButton::clicked, this, &OpenLinkDialog::openLink);
    connect(m_link, &QLineEdit::returnPressed, this, &OpenLinkDialog::openLink);

    connect(m_session, &ServerSession::loggedIn, this, [this] {
        if (!m_pending_alias.isEmpty()) {
            resolvePendingAlias();
        }
    });
    connect(m_session, &ServerSession::disconnected, this, [this](const QString& reason) {
        if (!m_pending_alias.isEmpty()) {
            m_message->setText(tr("Can't connect to the server: %1").arg(reason));
        }
    });
    connect(m_session, &ServerSession::aliasResolved, this, [this](const QString& alias, const QString& user_id) {
        if (alias == m_pending_alias) {
            emit chatRequested(user_id, alias);
            accept();
        }
    });
    connect(m_session, &ServerSession::aliasNotFound, this, [this](const QString& alias) {
        if (alias == m_pending_alias) {
            m_message->setText(tr("Nobody uses the name \"%1\" on this server").arg(alias));
            m_pending_alias.clear();
        }
    });
}

void OpenLinkDialog::openLink() {
    const std::optional<protocol::InviteLink> link = protocol::parseInviteLink(m_link->text().toStdString());
    if (!link) {
        m_message->setText(tr("This is not an invite link. It looks like emess://192.168.1.5:12345/alexander"));
        return;
    }

    m_pending_alias = QString::fromStdString(link->alias);
    const QString host = QString::fromStdString(link->host);
    if (host == m_session->host() && link->port == m_session->port() && m_session->isLoggedIn()) {
        resolvePendingAlias();
        return;
    }

    // The name is registered on the server from the link, so connect to it first
    m_message->setText(tr("Connecting to %1:%2...").arg(host).arg(link->port));
    m_session->connectToServer(host, link->port);
}

void OpenLinkDialog::resolvePendingAlias() {
    m_message->setText(tr("Looking for \"%1\"...").arg(m_pending_alias));
    m_session->resolveAlias(m_pending_alias);
}
