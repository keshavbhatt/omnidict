#include "ui/entry_view.h"

#include "core/settings.h"
#include "tk/ui/style.h"
#include "ui/theme.h"

#include <QFontInfo>
#include <QFontMetricsF>
#include <QHash>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QUrl>
#include <QWheelEvent>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

// mocks/od/od.css
constexpr int kColumnWidth = 720;
constexpr double kHeadwordScale = 1.7;
constexpr double kFrequencyScale = 0.8;
constexpr double kHeadingScale = 0.87; // "Synonyms", "Forms"
constexpr double kNumberColumn = 1.6;
constexpr double kLineHeight = 1.6; // of the text size
constexpr QChar kFilled(0x25C6);

/// The contract's HTML (DOCS/entry-html.md) arranged for the desktop: the sense's number in a
/// column of its own, a heading over each list of words, the examples beside a rule, and the
/// frequency marks explained. `compact` runs each sense on as one paragraph, for the popup.
QString arranged(QString html, bool compact)
{
    static const QRegularExpression kNumber(u"(<span class=\"num\">[^<]*</span>) "_s);
    static const QRegularExpression kBareNumber(
        u"(<span class=\"num\">[^<]*</span>)</p>\n<p class=\"def\">"_s);
    static const QRegularExpression kHeading(u"(<span class=\"rel-type\">[^<]*</span>) "_s);
    static const QRegularExpression kFrequency(u"<span class=\"freq\">([^<]*)</span>"_s);
    if (compact) {
        html.replace(u"</p>\n<p class=\"def\">"_s, u" "_s);
    } else {
        // A sense with no part of speech starts right after its number.
        html.replace(kBareNumber, u"\\1<span class=\"tab\">\t</span>"_s);
        html.replace(kNumber, u"\\1<span class=\"tab\">\t</span>"_s);
    }
    html.replace(kHeading, u"\\1<br>"_s);
    // Rich text draws a rule beside text only as the border of a table's cell.
    html.replace(u"<ul class=\"examples\">"_s,
                 u"<table class=\"examples\" cellspacing=\"0\" cellpadding=\"0\"><tr><td>"_s);
    html.replace(u"</ul>"_s, u"</td></tr></table>"_s);
    html.replace(u"<li>"_s, u"<p class=\"example\">"_s);
    html.replace(u"</li>"_s, u"</p>"_s);
    if (const QRegularExpressionMatch match = kFrequency.match(html); match.hasMatch()) {
        const QString marks = match.captured(1);
        const QString tip = QObject::tr("How common: %1 of %2").arg(marks.count(kFilled)).arg(marks.size());
        html.replace(match.capturedStart(), match.capturedLength(),
                     u"<span class=\"freq\" title=\"%1\">%2</span>"_s.arg(tip, marks));
    }
    return html;
}

/// The entry's style sheet, with a name for every value that restyle() fills in.
QString styleSheetPattern()
{
    return uR"(
        p { margin: 0; line-height: @lineHeight; }
        .hw-line { line-height: 100%; }
        .hw { font-size: @hwSize; font-weight: 600; color: @headword; }
        .roman { font-size: @romanSize; color: @muted; }
        .freq { font-size: @freqSize; color: @warm; letter-spacing: 1px; }
        .prons { color: @muted; margin-top: @small; }
        .sense-head { margin-top: @groups; margin-left: @indent; text-indent: -@indent; }
        .tab { white-space: pre; }
        .num { color: @number; font-weight: @weight; }
        .pos { font-weight: 600; }
        .pattern { color: @pattern; }
        .def { margin-left: @indent; }
        .label { color: @muted; }
        table.examples { margin-left: @indent; margin-top: @small; }
        table.examples td { border-left: 2px solid @border; padding-left: @items; }
        .example { color: @muted; margin-bottom: @small; }
        .example b { color: @text; }
        .rel, .forms { margin-top: @groups; }
        .sense .rel { margin-left: @indent; margin-top: @small; }
        .rel-type { font-size: @headSize; font-weight: 600; color: @muted; }
        .foot { margin-top: @sections; }
        .credit { color: @muted; font-size: @creditSize; border-top: 1px solid @border; padding-top: @items; }
        a { color: @link; text-decoration: none; }
    )"_s;
}

} // namespace

EntryView::EntryView(QWidget* parent)
    : QTextBrowser(parent)
{
    setObjectName(u"entry"_s);
    setAccessibleName(tr("Entry"));
    setOpenLinks(false);
    setOpenExternalLinks(false);
    setFrameShape(QFrame::NoFrame);
    viewport()->setAutoFillBackground(false); // the pane's shade shows through
    document()->setDocumentMargin(0);
    connect(this, &QTextBrowser::anchorClicked, this, &EntryView::onAnchorClicked);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, &EntryView::restyle);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &EntryView::restyle);
    restyle();
}

void EntryView::showEntry(const QString& html, const QString& credit)
{
    m_html = html;
    m_credit = credit;
    render();
    verticalScrollBar()->setValue(0);
}

void EntryView::setCompact(bool compact)
{
    m_compact = compact;
    restyle();
}

void EntryView::setTextPercent(int percent)
{
    if (percent != m_percent) {
        m_percent = percent;
        restyle();
    }
}

void EntryView::render()
{
    m_linkStart = -1;
    setExtraSelections({});
    if (m_html.isEmpty()) {
        return;
    }
    QString html = arranged(m_html, m_compact);
    if (!m_credit.isEmpty()) {
        html += u"<table class=\"foot\" width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                "<td class=\"credit\">"_s +
                m_credit.toHtmlEscaped() + u"</td></tr></table>"_s;
    }
    setHtml(html);
    // Space over and under the entry that scrolls with it.
    QTextFrameFormat page = document()->rootFrame()->frameFormat();
    page.setTopMargin(m_compact ? 0 : tk::ui::pad::sheet());
    page.setBottomMargin(m_compact ? 0 : tk::ui::pad::page());
    document()->rootFrame()->setFrameFormat(page);
}

void EntryView::fitColumn()
{
    if (m_compact) {
        setViewportMargins(0, 0, 0, 0);
        return;
    }
    // A line of text stays readable: the column stops growing with the window.
    const int side = tk::ui::pad::page();
    const int spare = width() - side - tk::ui::scaled(kColumnWidth);
    setViewportMargins(side, 0, std::max(side, spare), 0);
}

void EntryView::resizeEvent(QResizeEvent* event)
{
    fitColumn(); // before the text is wrapped: the column is narrower than a wide window
    QTextBrowser::resizeEvent(event);
}

QString EntryView::plainText() const
{
    QTextDocument document;
    document.setHtml(m_html + u"<p>"_s + m_credit.toHtmlEscaped() + u"</p>"_s);
    return document.toPlainText();
}

void EntryView::wheelEvent(QWheelEvent* event)
{
    // QTextEdit zooms on Ctrl+wheel: without limits, only the text without a set
    // size, and past the text-size setting. Ctrl+Plus, Ctrl+Minus and Ctrl+0 are
    // the way to change the size, so Ctrl+wheel does nothing here.
    if ((event->modifiers() & Qt::ControlModifier) != 0) {
        event->accept();
        return;
    }
    QTextBrowser::wheelEvent(event);
}

void EntryView::mouseMoveEvent(QMouseEvent* event)
{
    QTextBrowser::mouseMoveEvent(event);
    underlineLinkAt(event->position().toPoint());
}

void EntryView::leaveEvent(QEvent* event)
{
    QTextBrowser::leaveEvent(event);
    underlineLinkAt({-1, -1});
}

void EntryView::underlineLinkAt(const QPoint& pos)
{
    QTextFragment link;
    if (!anchorAt(pos).isEmpty()) {
        const int at = cursorForPosition(pos).position();
        const QTextBlock block = document()->findBlock(at);
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (fragment.charFormat().isAnchor() && at >= fragment.position() &&
                at <= fragment.position() + fragment.length()) {
                link = fragment;
            }
        }
    }
    const int start = link.isValid() ? link.position() : -1;
    if (start == m_linkStart) {
        return;
    }
    m_linkStart = start;
    if (!link.isValid()) {
        setExtraSelections({});
        return;
    }
    ExtraSelection underline;
    underline.cursor = QTextCursor(document());
    underline.cursor.setPosition(start);
    underline.cursor.setPosition(start + link.length(), QTextCursor::KeepAnchor);
    underline.format.setFontUnderline(true);
    setExtraSelections({underline});
}

/// The contract fixes the structure; the look is ours (mocks/main.html): the headword in the
/// headword colour, patterns green, labels and examples muted, links in the link colour.
void EntryView::restyle()
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    const AppColors own = appColors();
    const int text = entryPixels(m_percent);
    QFont font = tk::ui::font(tk::ui::Role::Body);
    font.setPixelSize(text);
    document()->setDefaultFont(font);
    const int column = qRound(text * kNumberColumn);
    const int indent = m_compact ? 0 : column;
    QTextOption option = document()->defaultTextOption();
    option.setTabStopDistance(column);
    document()->setDefaultTextOption(option);

    const auto px = [](double pixels) { return QString::number(qRound(pixels)) + u"px"_s; };
    const QHash<QString, QString> values = {
        {u"@text"_s, t.text.name()},
        {u"@muted"_s, t.muted.name()},
        {u"@border"_s, t.border.name()},
        {u"@link"_s, t.link.name()},
        {u"@headword"_s, own.headword.name()},
        {u"@pattern"_s, own.pattern.name()},
        {u"@warm"_s, own.warm.name()},
        {u"@hwSize"_s, px(text * kHeadwordScale)},
        {u"@romanSize"_s, px(text)},
        {u"@freqSize"_s, px(text * kFrequencyScale)},
        {u"@headSize"_s, px(text * kHeadingScale)},
        {u"@creditSize"_s, px(QFontInfo(tk::ui::font(tk::ui::Role::Small)).pixelSize())},
        {u"@indent"_s, px(indent)},
        {u"@number"_s, m_compact ? t.text.name() : t.muted.name()},
        {u"@weight"_s, m_compact ? u"600"_s : u"400"_s},
        {u"@small"_s, px(tk::ui::gap::small())},
        {u"@items"_s, px(tk::ui::gap::items())},
        {u"@groups"_s, px(tk::ui::gap::groups())},
        {u"@sections"_s, px(tk::ui::gap::sections())},
        // Qt counts from the font's own line, not from the size of its letters.
        {u"@lineHeight"_s,
         QString::number(std::max(100, qRound(kLineHeight * 100 * text / QFontMetricsF(font).height()))) +
             u'%'},
    };
    QString css = styleSheetPattern();
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        // Whole names only: "@text" is not a part of another one.
        css.replace(QRegularExpression(QRegularExpression::escape(it.key()) + u"\\b"_s), it.value());
    }
    document()->setDefaultStyleSheet(css);
    fitColumn();
    render(); // the style sheet applies to HTML set after it
}

void EntryView::onAnchorClicked(const QUrl& url)
{
    if (url.scheme() == u"lex"_s) {
        Q_EMIT headwordActivated(url.path());
    }
}

} // namespace omnidict::ui
