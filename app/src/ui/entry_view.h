#pragma once

#include "core/settings.h"

#include <QTextBrowser>

namespace omnidict::ui {

/// Shows one entry's HTML (DOCS/entry-html.md) as mocks/main.html draws it, followed by the
/// dictionary's credit line. The text has its own size, Text size in entries, on top of Size of
/// text and controls. `lex:` links become headwordActivated(); no other link is followed. Nearly
/// every word of an entry is a link, so a link is underlined only under the pointer.
class EntryView : public QTextBrowser
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(EntryView)

public:
    explicit EntryView(QWidget* parent = nullptr);
    ~EntryView() override = default;

    /// `credit` is plain text, shown under a rule at the end (the content
    /// licence asks for it on every entry).
    void showEntry(const QString& html, const QString& credit);
    /// Text size in entries, in percent (core::Settings::entryTextPercent).
    void setTextPercent(int percent);
    /// Without the main pane's margins, for the quick lookup popup, whose own padding
    /// lines the entry up with its dictionary name (mocks/quick-lookup.html).
    void setCompact(bool compact);
    /// The entry as plain text, for the clipboard.
    [[nodiscard]] QString plainText() const;

Q_SIGNALS:
    void headwordActivated(const QString& headword);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void restyle();
    void render();
    void fitColumn();
    void underlineLinkAt(const QPoint& pos);
    void onAnchorClicked(const QUrl& url);

    QString m_html;
    QString m_credit;
    int m_percent = core::Settings::kDefaultEntryTextPercent;
    int m_linkStart = -1; ///< where the underlined link starts, -1 for none
    bool m_compact = false;
};

} // namespace omnidict::ui
