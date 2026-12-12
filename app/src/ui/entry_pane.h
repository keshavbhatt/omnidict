#pragma once

#include "tk/ui/surfaces.h"

class QLabel;
class QStackedWidget;
class QToolButton;

namespace tk::ui {
class ElidedLabel;
}

namespace omnidict::ui {

class EntryView;
class StatePane;

/// The right of the window (mocks/main.html): an entry under its bar (Back, Forward, where it
/// comes from, Copy, the star), or a message in its place. Its keys belong to the window; the
/// buttons only name them.
class EntryPane : public tk::ui::Pane
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(EntryPane)

public:
    explicit EntryPane(QWidget* parent = nullptr);
    ~EntryPane() override;

    /// `source` is the dictionary's name, shown in the bar.
    void showEntry(const QString& html, const QString& credit, const QString& source, bool favourite);
    /// A message in the entry's place, without the bar unless `withBar` (Back still works, from a
    /// link that leads nowhere). Add its buttons to what is returned.
    tk::ui::EmptyState* showMessage(const QString& icon, const QString& title, const QString& text,
                                    bool withBar = false);
    void showLoading(const QString& words);

    [[nodiscard]] bool showsEntry() const;
    [[nodiscard]] EntryView* entry() const { return m_entry; }
    [[nodiscard]] StatePane* message() const { return m_message; }
    [[nodiscard]] bool isFavourite() const { return m_favourite; }
    void setFavourite(bool favourite);
    /// `toList`: in one column, Back leads to the results.
    void setNavigation(bool back, bool forward, bool toList);
    /// In one column the pane has the window to itself: the bar stays, with the way back.
    void setAlone(bool alone);

Q_SIGNALS:
    void backRequested();
    void forwardRequested();
    void copyRequested();
    /// The star was clicked; isFavourite() already says what is asked for.
    void favouriteToggled(bool favourite);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QWidget* buildBar();
    void refreshStar();
    void showBar(bool wanted);

    // Filled by buildBar(), so before m_bar.
    QToolButton* m_back = nullptr;
    QToolButton* m_forward = nullptr;
    tk::ui::ElidedLabel* m_source = nullptr;
    QToolButton* m_copy = nullptr;
    QToolButton* m_star = nullptr;
    QWidget* m_bar;
    QStackedWidget* m_stack;
    EntryView* m_entry;
    StatePane* m_message;
    bool m_favourite = false;
    bool m_barWanted = false;
    bool m_alone = false;
};

} // namespace omnidict::ui
