#ifndef CHATS_COMMON_H
#define CHATS_COMMON_H

#include "user_message_box.h"

#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QResizeEvent>
#include <QScrollArea>

class QLabel;

class ChatsCommon : public QWidget {
    Q_OBJECT
public:
    ChatsCommon(QWidget* parent = nullptr);
    ~ChatsCommon();

    void setHeaderText(const QString& text);
    void setDraft(const QString& text);

    // constexpr int getTextEditSize() const {
    //     return TEXT_EDIT_SIZE;
    // }

private:
    void resizeEvent(QResizeEvent* event) override;

    void installDialogIcons();

    void createScrollArea();
    void createMessageLabel(const QString& message, const Qt::AlignmentFlag align_side);
    // QString wrappedText(const QString& message, const int max_width, const QFontMetrics& metrics);
    // TODO: Delete or write
    QSize calcMessageLabelSize();
    int messageLabelWidth() const;

private:
    static constexpr int m_TEXT_EDIT_SIZE = 75;

    QVBoxLayout* m_layout;
    QLabel* m_header;

    QScrollArea* m_scroll_area;
    QWidget*     m_scroll_widget;
    QVBoxLayout* m_scroll_layout;

    // QSpacerItem* message_layout_spacer;
    const QSize m_MESSAGE_INDENT { 100, 10 };
    // Try to calculate m_DEFAULT_INDENT
    const int m_DEFAULT_INDENT { 30 };

    QHBoxLayout* m_layout_message_box;
    UserMessageBox* m_message_box;

public slots:
    void messageSending(const QString& message);
    void messageReceiving(const QString& message);

signals:
    void messageSubmitted(const QString& message);
};

#endif  // CHATS_COMMON_H
