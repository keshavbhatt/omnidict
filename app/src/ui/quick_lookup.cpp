#include "ui/quick_lookup.h"

#include "core/entry.h"
#include "core/settings.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/entry_view.h"
#include "ui/state_pane.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kWidth = 470;
constexpr int kHeight = 440;
constexpr int kTypingPauseMs = 150;
/// Closing (Escape, clicking elsewhere, the close button) rather than hiding: after a
/// cold `omnidict --popup` the popup is the only window, and closing it ends the app.
/// Waiting this long for the popup to become active before reading the selection
/// anyway: on X11 (and headless) the selection can be read without being active.
constexpr int kActivationWaitMs = 300;
constexpr int kMaxWordChars = 64;
constexpr int kMaxWords = 5;
constexpr int kAlsoInMax = 3;
constexpr int kSuggestions = 5;
constexpr int kSuggestionsShown = 3; // side by side in the popup

/// Request ids of the popup's own: far above the main window's, which count up from 1.
quint64 nextRequestId()
{
    static quint64 next = quint64{1} << 62U;
    return ++next;
}

} // namespace

QuickLookup::QuickLookup(services::LookupService* lookup, core::Settings& settings, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_lookup(lookup)
    , m_settings(settings)
    , m_pages(new QStackedWidget(this))
    , m_entryPage(buildEntryPage())
    , m_proPage(buildProPage())
    , m_message(new StatePane(this))
    , m_typingPause(new QTimer(this))
{
    setObjectName(u"quickLookup"_s);
    setWindowTitle(tk::ui::titleWithApp(tr("Quick lookup")));
    setAttribute(Qt::WA_TranslucentBackground); // paintEvent draws the rounded window

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(1, 1, 0, 1); // the border; a scroll bar reaches the right edge
    column->setSpacing(0);
    column->addWidget(buildHeader());
    m_message->setObjectName(u"quickMessage"_s);
    m_pages->addWidget(m_entryPage);
    m_pages->addWidget(m_message);
    m_pages->addWidget(m_proPage);
    column->addWidget(m_pages, 1);
    column->addWidget(buildFooter());

    m_typingPause->setSingleShot(true);
    m_typingPause->setInterval(kTypingPauseMs);
    connect(m_typingPause, &QTimer::timeout, this, &QuickLookup::search);
    connect(m_search, &QLineEdit::textChanged, m_typingPause, qOverload<>(&QTimer::start));
    connect(m_search, &QLineEdit::returnPressed, this,
            [this] { Q_EMIT openInMain(m_search->text().trimmed()); });
    connect(m_entry, &EntryView::headwordActivated, this, &QuickLookup::lookUp);
    connect(lookup, &services::LookupService::searchFinished, this, &QuickLookup::onSearchFinished);
    connect(lookup, &services::LookupService::entryLoaded, this, &QuickLookup::onEntryLoaded);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &QuickLookup::fitSize);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, qOverload<>(&QWidget::update));
    fitSize();
    showEmpty();
}

void QuickLookup::fitSize()
{
    resize(tk::ui::scaled(kWidth), tk::ui::scaled(kHeight));
}

void QuickLookup::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(tk::ui::tokens().border);
    painter.setBrush(tk::ui::tokens().elevated);
    const qreal corner = tk::ui::radius::card();
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), corner, corner);
}

QWidget* QuickLookup::buildHeader()
{
    auto* header = new QWidget(this);
    header->setObjectName(u"quickHeader"_s);
    header->installEventFilter(this); // dragging its empty part moves the frameless window
    auto* row = new QHBoxLayout(header);
    row->setContentsMargins(tk::ui::gap::items(), tk::ui::gap::items(), tk::ui::gap::items(),
                            tk::ui::gap::items());
    row->setSpacing(tk::ui::gap::related());
    m_search = tk::ui::searchField(tr("Look up a word"), {}, header);
    m_search->setObjectName(u"quickSearch"_s);
    m_search->installEventFilter(this); // Esc closes; it does not only empty the field
    row->addWidget(m_search, 1);
    QToolButton* close =
        tk::ui::iconButton(u"x"_s, tr("Close"), {}, tk::ui::Kind::Flat, tk::ui::Size::Default, header);
    close->setToolTip(tk::ui::tipWithKey(tr("Close"), QKeySequence(Qt::Key_Escape)));
    close->setObjectName(u"quickClose"_s);
    connect(close, &QToolButton::clicked, this, &QWidget::close);
    row->addWidget(close);
    return header;
}

QWidget* QuickLookup::buildEntryPage()
{
    auto* page = new QWidget(this);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(tk::ui::pad::card(), tk::ui::gap::small(), 0, tk::ui::pad::card());
    column->setSpacing(tk::ui::gap::small());
    m_dictionaryName = tk::ui::sectionLabel({}, page);
    m_dictionaryName->setObjectName(u"quickDictionary"_s);
    column->addWidget(m_dictionaryName);
    m_entry = new EntryView(page);
    m_entry->setObjectName(u"quickEntry"_s);
    m_entry->setCompact(true);
    column->addWidget(m_entry, 1);
    m_also = tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, page);
    m_also->setObjectName(u"quickAlso"_s);
    m_also->setTextFormat(Qt::RichText);
    m_also->setWordWrap(true);
    m_also->setContentsMargins(0, 0, tk::ui::pad::card(), 0);
    m_also->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    connect(m_also, &QLabel::linkActivated, this, &QuickLookup::openLink);
    column->addWidget(m_also);
    return page;
}

QWidget* QuickLookup::buildProPage()
{
    // mocks/pro-prompts.html, Quick lookup on Free.
    auto* page = new QWidget(this);
    page->setObjectName(u"quickPro"_s);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(tk::ui::pad::card(), tk::ui::gap::items(), tk::ui::pad::card(),
                               tk::ui::pad::card());
    column->setSpacing(tk::ui::gap::related());
    column->addWidget(
        tk::ui::label(tr("Use quick lookup with Pro"), tk::ui::Role::Heading, tk::ui::Tone::Text, page));
    column->addWidget(new tk::ui::Paragraph(tr("See what a word means right here, from any app. Free looks "
                                               "words up in Omnidict's own window."),
                                            page));
    m_proNote = tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, page);
    m_proNote->setObjectName(u"quickProNote"_s);
    m_proNote->setTextFormat(Qt::RichText);
    m_proNote->setWordWrap(true);
    m_proNote->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    connect(m_proNote, &QLabel::linkActivated, this, &QuickLookup::openLink);
    column->addWidget(m_proNote);
    column->addStretch(1);
    return page;
}

QWidget* QuickLookup::buildFooter()
{
    auto* foot = new QWidget(this);
    auto* column = new QVBoxLayout(foot);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(tk::ui::hairline(foot));
    auto* row = new QHBoxLayout;
    row->setContentsMargins(tk::ui::gap::groups(), tk::ui::gap::items(), tk::ui::gap::groups(),
                            tk::ui::gap::items());
    row->setSpacing(tk::ui::gap::related());
    column->addLayout(row);

    m_hint = new QWidget(foot);
    auto* hint = new QHBoxLayout(m_hint);
    hint->setContentsMargins(0, 0, 0, 0);
    hint->setSpacing(tk::ui::gap::small());
    hint->addWidget(tk::ui::keyCaps(tk::ui::keyText(QKeySequence(Qt::Key_Escape)), m_hint));
    hint->addWidget(tk::ui::label(tr("closes"), tk::ui::Role::Small, tk::ui::Tone::Muted, m_hint));
    row->addWidget(m_hint);

    const auto add = [foot](const QString& text, const QString& name, tk::ui::Kind kind, const QString& icon,
                            const QString& tip) {
        QPushButton* button = tk::ui::button(text, kind, tk::ui::Size::Small, icon, foot);
        button->setObjectName(name);
        button->setToolTip(tip);
        return button;
    };
    const QString openTip = tk::ui::tipWithKey(tr("Open in Omnidict"), QKeySequence(Qt::Key_Return));
    m_free = add(tr("Look it up in Omnidict"), u"quickFree"_s, tk::ui::Kind::Default, {}, openTip);
    m_open = add(tr("Open in Omnidict"), u"quickOpen"_s, tk::ui::Kind::Default, u"external-link"_s, openTip);
    m_plan = add(tr("Choose a plan"), u"quickPlan"_s, tk::ui::Kind::Primary, u"external-link"_s,
                 tr("Opens the checkout in your browser, with the prices in your currency"));
    for (const QPushButton* button : {m_free, m_open}) {
        connect(button, &QPushButton::clicked, this,
                [this] { Q_EMIT openInMain(m_search->text().trimmed()); });
    }
    connect(m_plan, &QPushButton::clicked, this, [this] {
        if (const services::ProStatus* pro = m_pro.data(); pro != nullptr) {
            QDesktopServices::openUrl(pro->checkoutUrl(services::ProStatus::Source::QuickLookup));
        }
        close();
    });
    row->addWidget(m_free);
    row->addStretch(1);
    row->addWidget(m_open);
    row->addWidget(m_plan);
    return foot;
}

void QuickLookup::setProStatus(services::ProStatus* pro)
{
    if (m_pro != nullptr) {
        disconnect(m_pro, nullptr, this, nullptr);
    }
    m_pro = pro;
    if (pro != nullptr) {
        const auto again = [this] {
            if (isVisible()) {
                search();
            } else {
                refreshFooter();
            }
        };
        connect(pro, &services::ProStatus::statusChanged, this, again);
        connect(pro, &services::ProStatus::checkingChanged, this, [this] {
            if (proOnly()) {
                showProOnly(m_search->text().trimmed());
            }
        });
    }
    refreshFooter();
}

bool QuickLookup::proOnly() const
{
    const services::ProStatus* pro = m_pro.data();
    return pro != nullptr && !pro->hasPro();
}

void QuickLookup::refreshFooter()
{
    const bool free = proOnly();
    m_hint->setVisible(!free);
    m_free->setVisible(free);
    m_plan->setVisible(free);
    m_open->setVisible(!free && m_pages->currentWidget() == m_entryPage);
}

void QuickLookup::showProOnly(const QString& text)
{
    const QString instead = text.isEmpty()
                                ? tr("Looking words up in Omnidict is free.")
                                : tr("Looking %1 up in Omnidict is free.").arg(text.toHtmlEscaped());
    const QString check =
        m_pro->checking() ? tr("Checking with Ktechpit...")
                          : tr("Bought already? %1.").arg(tk::ui::inlineLink(u"#check"_s, tr("Check again")));
    m_proNote->setText(instead + u' ' + tk::ui::inlineLink(u"#whatpro"_s, tr("What Pro adds")) + u". "_s +
                       check);
    m_pages->setCurrentWidget(m_proPage);
    refreshFooter();
}

void QuickLookup::showEmpty()
{
    m_message->showMessage(u"book-open"_s, tr("Look up a word"),
                           tr("Type it here, or select it in the other app before you press the shortcut."));
    m_pages->setCurrentWidget(m_message);
    refreshFooter();
}

void QuickLookup::setDictionaries(const QList<services::DictionaryInfo>& dictionaries)
{
    m_dictionaries = dictionaries;
}

void QuickLookup::present(const QString& word, const QByteArray& activationToken, bool pickSelection)
{
    m_wasActive = false;
    m_pickWordOnActivation = word.trimmed().isEmpty() && pickSelection;
    if (!word.trimmed().isEmpty()) {
        lookUp(word.trimmed());
    } else if (!pickSelection) {
        lookUp({}); // an empty field, ready for typing
    }
    if (!activationToken.isEmpty()) {
        // Qt reads it once when the window asks to be activated (Wayland xdg-activation).
        qputenv("XDG_ACTIVATION_TOKEN", activationToken);
    }
    show();
    raise();
    activateWindow();
    m_search->setFocus();
    if (m_pickWordOnActivation) {
        // On Wayland the selection is only offered to the active window: wait for that,
        // but not forever (X11 and headless give it without).
        QTimer::singleShot(kActivationWaitMs, this, [this] {
            if (m_pickWordOnActivation) {
                pickInitialWord();
            }
        });
    }
}

void QuickLookup::lookUp(const QString& word)
{
    m_search->setText(word);
    m_search->selectAll(); // typing replaces it
    m_typingPause->stop();
    search();
}

QString QuickLookup::wordFrom(const QString& text)
{
    QString line = text.section(u'\n', 0, 0).simplified();
    if (line.isEmpty() || line.size() > kMaxWordChars || line.count(u' ') >= kMaxWords) {
        return {};
    }
    return line;
}

void QuickLookup::pickInitialWord()
{
    m_pickWordOnActivation = false;
    const QClipboard* clipboard = QGuiApplication::clipboard();
    QString word;
    if (clipboard->supportsSelection()) {
        word = wordFrom(clipboard->text(QClipboard::Selection));
    }
    if (word.isEmpty()) {
        word = wordFrom(clipboard->text(QClipboard::Clipboard)); // GNOME: copy, then the shortcut
    }
    if (!word.isEmpty()) {
        lookUp(word);
    }
}

void QuickLookup::search()
{
    const QString text = m_search->text().trimmed();
    m_searchRequest = nextRequestId();
    m_entryRequest = 0;
    if (proOnly()) {
        showProOnly(text);
        return;
    }
    if (text.isEmpty() || m_lookup == nullptr) {
        showEmpty();
        return;
    }
    const core::SearchQuery query{.text = text,
                                  .perDictionary = 1,
                                  .fullTextPerDictionary = 0,
                                  .suggestions = m_settings.suggestSpellings() ? kSuggestions : 0,
                                  .order = m_settings.dictionaryOrder(),
                                  .excluded = m_settings.disabledDictionaries()};
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::search, Qt::QueuedConnection,
                              m_searchRequest, query);
}

void QuickLookup::onSearchFinished(quint64 requestId, const core::SearchResults& results,
                                   const QStringList& /*favorites*/)
{
    if (requestId != m_searchRequest) {
        return; // the main window's, or typed on since
    }
    if (results.headwords.isEmpty() || results.headwords.first().rows.isEmpty()) {
        showNothingFound(results.text.trimmed(), results.suggestions);
        return;
    }
    const core::ResultGroup& best = results.headwords.first();
    m_dictionaryName->setText(best.dictName);
    showOtherDictionaries(best.rows.first().headword, results);
    m_entryRequest = nextRequestId();
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::loadEntry, Qt::QueuedConnection,
                              m_entryRequest, best.dictId, best.rows.first().id);
}

void QuickLookup::showOtherDictionaries(const QString& headword, const core::SearchResults& results)
{
    QStringList links;
    for (qsizetype i = 1; i < results.headwords.size() && links.size() < kAlsoInMax; ++i) {
        const core::ResultGroup& group = results.headwords.at(i);
        if (!group.rows.isEmpty() &&
            group.rows.first().headword.compare(headword, Qt::CaseInsensitive) == 0) {
            links << tk::ui::inlineLink(u"entry:%1/%2"_s.arg(group.dictId).arg(group.rows.first().id),
                                        group.dictName);
        }
    }
    m_also->setText(links.isEmpty() ? QString() : tr("Also in %1").arg(links.join(u", "_s)));
    m_also->setVisible(!links.isEmpty());
}

void QuickLookup::showNothingFound(const QString& text, const QList<core::SuggestedWord>& suggestions)
{
    QStringList words;
    for (const core::SuggestedWord& suggestion : suggestions) {
        if (!words.contains(suggestion.entry.headword) && words.size() < kSuggestionsShown) {
            words << suggestion.entry.headword;
        }
    }
    tk::ui::EmptyState* message =
        m_message->showMessage(u"search"_s, tr("No entry for \"%1\"").arg(text),
                               words.isEmpty() ? tr("Check the spelling, or use a wildcard such as bio*.")
                                               : tr("Did you mean one of these?"));
    for (const QString& word : std::as_const(words)) {
        QPushButton* pick =
            tk::ui::button(tk::ui::buttonText(word), tk::ui::Kind::Default, tk::ui::Size::Small, {}, message);
        pick->setObjectName(u"quickSuggestion"_s);
        connect(pick, &QPushButton::clicked, this, [this, word] { lookUp(word); });
        message->addAction(pick);
    }
    m_pages->setCurrentWidget(m_message);
    refreshFooter();
}

void QuickLookup::onEntryLoaded(quint64 requestId, const QString& dictId, const core::Entry& entry,
                                const QString& html, bool /*favorite*/)
{
    if (requestId != m_entryRequest) {
        return;
    }
    const services::DictionaryInfo* info = dictionary(dictId);
    if (info != nullptr) {
        m_dictionaryName->setText(info->name);
    }
    m_entry->setTextPercent(m_settings.entryTextPercent());
    m_entry->showEntry(html, info != nullptr ? info->attribution : QString());
    m_pages->setCurrentWidget(m_entryPage);
    refreshFooter();
    Q_EMIT entryShown(dictId, entry.headword);
}

void QuickLookup::openLink(const QString& href)
{
    if (href == u"#whatpro"_s) {
        close();
        Q_EMIT proRequested();
        return;
    }
    if (href == u"#check"_s) {
        if (services::ProStatus* pro = m_pro.data(); pro != nullptr) {
            pro->refresh();
        }
        return;
    }
    if (href.startsWith(u"entry:"_s)) {
        // entry:<dictId>/<entryId>: that dictionary's entry for the same word.
        const QString rest = href.mid(6);
        const QString dictId = rest.section(u'/', 0, 0);
        const qint64 entryId = rest.section(u'/', 1, 1).toLongLong();
        m_entryRequest = nextRequestId();
        QMetaObject::invokeMethod(m_lookup, &services::LookupService::loadEntry, Qt::QueuedConnection,
                                  m_entryRequest, dictId, entryId);
    }
}

const services::DictionaryInfo* QuickLookup::dictionary(const QString& dictId) const
{
    const auto it = std::ranges::find_if(
        m_dictionaries, [&](const services::DictionaryInfo& info) { return info.dictId == dictId; });
    return it != m_dictionaries.end() ? &(*it) : nullptr;
}

void QuickLookup::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void QuickLookup::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() != QEvent::ActivationChange) {
        return;
    }
    if (isActiveWindow()) {
        m_wasActive = true;
        if (m_pickWordOnActivation) {
            pickInitialWord(); // Wayland offers the selection now
        }
        return;
    }
    if (m_wasActive && isVisible()) {
        close(); // clicked elsewhere: a popup, not a window to keep around
    }
}

bool QuickLookup::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_search) {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            close();
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }
    if (event->type() == QEvent::MouseButtonPress &&
        static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        if (QWindow* window = windowHandle()) {
            window->startSystemMove(); // no title bar to drag by
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace omnidict::ui
