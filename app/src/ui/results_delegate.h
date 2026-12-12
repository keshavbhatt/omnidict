#pragma once

#include <QPersistentModelIndex>
#include <QStyledItemDelegate>

class QAbstractItemView;

namespace omnidict::ui {

/// Paints the result list as mocks/main.html draws it: quiet headings with an optional link at
/// the right, entry rows as a headword over a muted preview in a rounded row, with the favourite
/// star. Every size and colour comes from the design system, so the list follows Size of text
/// and controls.
class ResultsDelegate : public QStyledItemDelegate
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ResultsDelegate)

public:
    /// `view` shows a hand over a heading's link and underlines it.
    explicit ResultsDelegate(QAbstractItemView* view);
    ~ResultsDelegate() override = default;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                   const QModelIndex& index) override;

Q_SIGNALS:
    /// The link of a heading (such as Recent's "Clear") was clicked.
    void actionActivated(const QModelIndex& index);

protected:
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option,
                     const QModelIndex& index) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void paintHeading(QPainter* painter, const QRect& rect, const QModelIndex& index) const;
    void setHotLink(const QModelIndex& index);

    QAbstractItemView* m_view;
    QPersistentModelIndex m_hotLink; ///< the heading whose link is under the pointer
};

} // namespace omnidict::ui
