#include "ui/state_pane.h"

#include "tk/ui/style.h"
#include "ui/scroll_body.h"

#include <QVBoxLayout>

namespace omnidict::ui {

StatePane::StatePane(QWidget* parent)
    : QScrollArea(parent)
{
    // It scrolls where the room is short (a small window, large text).
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFocusPolicy(Qt::NoFocus);
    auto* content = new ScrollBody;
    setWidget(content);
    content->setAutoFillBackground(false); // the pane's shade shows through
    viewport()->setAutoFillBackground(false);
    m_column = new QVBoxLayout(content);
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(0);
    m_column->addStretch(1);
    m_column->addStretch(1);
}

StatePane::~StatePane() = default;

void StatePane::clear()
{
    // Later: a button of the message may be what asked for the next one.
    for (QWidget* part : {static_cast<QWidget*>(m_message), m_extra}) {
        if (part != nullptr) {
            part->hide();
            m_column->removeWidget(part);
            part->deleteLater();
        }
    }
    m_message = nullptr;
    m_extra = nullptr;
    m_title.clear();
}

tk::ui::EmptyState* StatePane::showMessage(const QString& icon, const QString& title, const QString& text,
                                           tk::ui::EmptyKind kind)
{
    clear();
    m_message = new tk::ui::EmptyState(icon, title, text, kind, widget());
    m_column->insertWidget(1, m_message);
    m_message->show();
    m_title = title;
    return m_message;
}

void StatePane::showLoading(const QString& words)
{
    clear();
    m_message = new tk::ui::EmptyState({}, {}, {}, tk::ui::EmptyKind::Neutral, widget());
    m_message->setLoading(words);
    m_column->insertWidget(1, m_message);
    m_message->show();
}

void StatePane::setExtra(QWidget* extra)
{
    m_extra = extra;
    extra->setParent(widget());
    if (m_message != nullptr && m_message->layout() != nullptr) {
        QMargins margins = m_message->layout()->contentsMargins();
        margins.setBottom(0); // the extra follows the message closely
        m_message->layout()->setContentsMargins(margins);
    }
    m_column->insertWidget(2, extra);
    extra->show();
}

QString StatePane::title() const
{
    return m_title;
}

} // namespace omnidict::ui
