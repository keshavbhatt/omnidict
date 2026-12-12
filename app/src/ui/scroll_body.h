#pragma once

#include <QWidget>

namespace omnidict::ui {

/// What a scroll area shows when it has wrapped text. Its least height is the one for the width
/// it has: Qt takes the height the text would need in its narrowest column, and the scroll bar
/// then stays with nothing to scroll.
class ScrollBody : public QWidget
{
public:
    using QWidget::QWidget;

    [[nodiscard]] QSize minimumSizeHint() const override { return {QWidget::minimumSizeHint().width(), 0}; }
};

} // namespace omnidict::ui
