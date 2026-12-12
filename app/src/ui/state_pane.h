#pragma once

#include "tk/ui/surfaces.h"

#include <QScrollArea>

class QVBoxLayout;

namespace omnidict::ui {

/// An area with nothing to list: one message of the design system at a time (why it is empty,
/// and the next step), or the ring while it loads.
class StatePane : public QScrollArea
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(StatePane)

public:
    explicit StatePane(QWidget* parent = nullptr);
    ~StatePane() override;

    /// Replaces what the area says. Add the buttons to what is returned.
    tk::ui::EmptyState* showMessage(const QString& icon, const QString& title, const QString& text,
                                    tk::ui::EmptyKind kind = tk::ui::EmptyKind::Neutral);
    /// The ring over `words`.
    void showLoading(const QString& words);
    /// `extra` under the message, centred (the cards of the first run); taken over, and gone
    /// with the next message.
    void setExtra(QWidget* extra);
    /// The message's title; empty while loading. For tests and screen readers.
    [[nodiscard]] QString title() const;

private:
    void clear();

    QVBoxLayout* m_column = nullptr;
    tk::ui::EmptyState* m_message = nullptr;
    QWidget* m_extra = nullptr;
    QString m_title;
};

} // namespace omnidict::ui
