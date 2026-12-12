#include "ui/results_delegate.h"

#include "models/results_model.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "ui/theme.h"

#include <QAbstractItemView>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QtMath>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

using Model = models::ResultsModel;
using Kind = Model::RowKind;
using tk::ui::Role;

constexpr qreal kHeadingHeight = 22;
constexpr qreal kRowPadY = 6;
constexpr qreal kSideShare = 0.5; // the dictionary's name takes at most this much of a row

Kind kindOf(const QModelIndex& index)
{
    return index.data(Model::KindRole).value<Kind>();
}

bool isHeading(const QModelIndex& index)
{
    return kindOf(index) == Kind::Section || kindOf(index) == Kind::Dictionary;
}

/// `text` elided into `width`, drawn from `at` on the baseline; returns the width drawn.
qreal drawLine(QPainter* painter, const QPointF& at, qreal width, const QFont& font, const QColor& color,
               const QString& text)
{
    const QFontMetricsF metrics(font);
    const QString shown = metrics.elidedText(text, Qt::ElideRight, width);
    painter->setFont(font);
    painter->setPen(color);
    painter->drawText(at, shown);
    return metrics.horizontalAdvance(shown);
}

/// A heading without the space over it, which sets its group apart from the one before.
QRect headingRect(const QRect& rect, const QModelIndex& index)
{
    const int over = index.row() == 0 ? 0 : tk::ui::gap::groups() - tk::ui::gap::small();
    return rect.adjusted(tk::ui::pad::row(), over, -tk::ui::pad::row(), -tk::ui::gap::small());
}

/// Where a heading's link is drawn, for painting and for clicks.
QRect linkRect(const QRect& rect, const QModelIndex& index)
{
    const QString text = index.data(Model::ActionTextRole).toString();
    if (text.isEmpty()) {
        return {};
    }
    const QRect area = headingRect(rect, index);
    const int width = qCeil(QFontMetricsF(tk::ui::font(Role::Small)).horizontalAdvance(text));
    return {area.right() - width, area.top(), width + 1, area.height()};
}

/// The right-hand side of an entry row: the star, then a short muted label left of it. Returns
/// what is left of `content` for the headword and preview.
QRectF paintTrailing(QPainter* painter, const QModelIndex& index, QRectF content)
{
    if (index.data(Model::FavoriteRole).toBool()) {
        const int side = tk::ui::size::icon();
        const qreal dpr = painter->device() != nullptr ? painter->device()->devicePixelRatioF() : 1.0;
        const QPointF at(content.right() - side, content.center().y() - (side / 2.0));
        painter->drawPixmap(at, tk::ui::icons::pixmap(u"star-filled"_s, appColors().warm, side, dpr));
        content.setRight(at.x() - tk::ui::gap::related());
    }
    const QString side = index.data(Model::SideTextRole).toString();
    if (!side.isEmpty()) {
        const QFont font = tk::ui::font(Role::Small);
        const QFontMetricsF metrics(font);
        const qreal width =
            std::min(std::ceil(metrics.horizontalAdvance(side)), content.width() * kSideShare);
        const qreal base = content.center().y() + ((metrics.ascent() - metrics.descent()) / 2);
        drawLine(painter, {content.right() - width, base}, width, font, tk::ui::tokens().muted, side);
        content.setRight(content.right() - width - tk::ui::gap::related());
    }
    return content;
}

void paintEntry(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    const QRectF row = QRectF(option.rect).adjusted(0, 0, 0, -tk::ui::gap::tight());
    const bool selected = (option.state & QStyle::State_Selected) != 0;
    const bool hovered = (option.state & QStyle::State_MouseOver) != 0;
    if (selected || hovered) {
        QPainterPath path;
        path.addRoundedRect(row, tk::ui::radius::control, tk::ui::radius::control);
        painter->fillPath(path, selected ? t.accentSoft : t.hover);
    }
    const qreal padY = tk::ui::scaled(kRowPadY);
    const QRectF content =
        paintTrailing(painter, index, row.adjusted(tk::ui::pad::row(), padY, -tk::ui::pad::row(), -padY));

    const QFont headword = tk::ui::font(Role::BodyStrong);
    const QFont small = tk::ui::font(Role::Small);
    const qreal base = content.top() + QFontMetricsF(headword).ascent();
    const qreal used = drawLine(painter, {content.left(), base}, content.width(), headword,
                                selected ? t.accent : t.text, index.data(Qt::DisplayRole).toString());
    // A form found in place of its headword: "ran from run".
    const QString via = index.data(Model::DetailRole).toString();
    const qreal viaLeft = content.left() + used + tk::ui::gap::small();
    if (!via.isEmpty() && viaLeft < content.right()) {
        drawLine(painter, {viaLeft, base}, content.right() - viaLeft, small, t.muted, via);
    }
    drawLine(painter, {content.left(), content.bottom() - QFontMetricsF(small).descent()}, content.width(),
             small, t.muted, index.data(Model::PreviewRole).toString());
}

void paintNote(QPainter* painter, const QRect& rect, const QModelIndex& index)
{
    painter->setFont(tk::ui::font(Role::Small));
    painter->setPen(tk::ui::tokens().muted);
    painter->drawText(rect.adjusted(tk::ui::pad::row(), tk::ui::gap::small(), -tk::ui::pad::row(), 0),
                      Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                      index.data(Qt::DisplayRole).toString());
}

} // namespace

ResultsDelegate::ResultsDelegate(QAbstractItemView* view)
    : QStyledItemDelegate(view)
    , m_view(view)
{
    view->viewport()->installEventFilter(this);
}

void ResultsDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                            const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    switch (kindOf(index)) {
    case Kind::Section:
    case Kind::Dictionary:
        paintHeading(painter, option.rect, index);
        break;
    case Kind::Note:
        paintNote(painter, option.rect, index);
        break;
    case Kind::Entry:
        paintEntry(painter, option, index);
        break;
    }
    painter->restore();
}

void ResultsDelegate::paintHeading(QPainter* painter, const QRect& rect, const QModelIndex& index) const
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    const QRectF area = headingRect(rect, index);
    const QRect link = linkRect(rect, index);
    const qreal right = link.isNull() ? area.right() : link.left() - tk::ui::gap::related();
    const QFont label = tk::ui::font(Role::Label);
    QFont small = tk::ui::font(Role::Small);
    const QFontMetricsF metrics(label);
    const qreal base = area.center().y() + ((metrics.ascent() - metrics.descent()) / 2);
    const qreal used = drawLine(painter, {area.left(), base}, right - area.left(), label, t.muted,
                                index.data(Qt::DisplayRole).toString());
    const QString detail = index.data(Model::DetailRole).toString();
    const qreal detailLeft = area.left() + used + tk::ui::gap::small();
    if (!detail.isEmpty() && detailLeft < right) {
        drawLine(painter, {detailLeft, base}, right - detailLeft, small, t.faint, detail);
    }
    if (!link.isNull()) {
        small.setUnderline(m_hotLink == index);
        drawLine(painter, QPointF(link.left(), base), link.width() + 1, small, t.link,
                 index.data(Model::ActionTextRole).toString());
    }
}

QSize ResultsDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const int width = option.rect.width();
    const QFontMetrics small(tk::ui::font(Role::Small));
    switch (kindOf(index)) {
    case Kind::Section:
    case Kind::Dictionary: {
        const int over = index.row() == 0 ? 0 : tk::ui::gap::groups() - tk::ui::gap::small();
        return {width, tk::ui::scaled(kHeadingHeight) + tk::ui::gap::small() + over};
    }
    case Kind::Note: {
        const int room = (m_view != nullptr ? m_view->viewport()->width() : width) - (2 * tk::ui::pad::row());
        const QRect words = small.boundingRect(QRect(0, 0, std::max(room, 1), QWIDGETSIZE_MAX),
                                               Qt::TextWordWrap, index.data(Qt::DisplayRole).toString());
        return {width, words.height() + (2 * tk::ui::gap::small())};
    }
    case Kind::Entry:
        break;
    }
    const int height = QFontMetrics(tk::ui::font(Role::BodyStrong)).height() + small.height() +
                       (2 * tk::ui::scaled(kRowPadY)) + tk::ui::gap::tight();
    return {width, height};
}

bool ResultsDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view,
                                const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if (event->type() == QEvent::ToolTip && kindOf(index) == Kind::Entry) {
        // The whole of a row whose preview is cut.
        const QString words =
            index.data(Qt::DisplayRole).toString() + u": "_s + index.data(Model::PreviewRole).toString();
        QToolTip::showText(event->globalPos(), words.toHtmlEscaped(), view);
        return true;
    }
    return QStyledItemDelegate::helpEvent(event, view, option, index);
}

bool ResultsDelegate::editorEvent(QEvent* event, QAbstractItemModel* model,
                                  const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if (event->type() == QEvent::MouseButtonRelease && isHeading(index)) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton &&
            linkRect(option.rect, index).contains(mouse->position().toPoint())) {
            Q_EMIT actionActivated(index);
            return true;
        }
    }
    return QStyledItemDelegate::editorEvent(event, model, option, index);
}

bool ResultsDelegate::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_view->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            const QPoint at = static_cast<QMouseEvent*>(event)->position().toPoint();
            const QModelIndex index = m_view->indexAt(at);
            const bool hot = index.isValid() && isHeading(index) &&
                             linkRect(m_view->visualRect(index), index).contains(at);
            setHotLink(hot ? index : QModelIndex());
        } else if (event->type() == QEvent::Leave) {
            setHotLink({});
        }
        return false;
    }
    return QStyledItemDelegate::eventFilter(watched, event);
}

void ResultsDelegate::setHotLink(const QModelIndex& index)
{
    if (m_hotLink == index) {
        return;
    }
    m_hotLink = index;
    if (index.isValid()) {
        m_view->viewport()->setCursor(Qt::PointingHandCursor);
    } else {
        m_view->viewport()->unsetCursor();
    }
    m_view->viewport()->update();
}

} // namespace omnidict::ui
