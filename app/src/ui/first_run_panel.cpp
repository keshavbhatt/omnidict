#include "ui/first_run_panel.h"

#include "services/dictionary_manager.h"
#include "tk/ui/buttons.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/download_pace.h"
#include "ui/sheets.h"
#include "ui/shortcut_list.h"
#include "ui/state_pane.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
constexpr int kCards = 3;
constexpr int kCardWidth = 226; // three of them and their gaps make 720
constexpr int kFootHeight = 34;
constexpr int kCardsStretch = 1000; // the cards first, up to their width, then the sides

/// The catalogue's dictionaries, the suggested ones first: English WordNet (small, with
/// synonyms), English Wiktionary, then the most asked-for pair (owner, 2026-10-05).
QList<core::CatalogEntry> suggested(const QList<core::CatalogEntry>& all)
{
    static const QStringList kFirst = {u"oewn-en"_s, u"wikt-en"_s, u"wikt-es-en"_s};
    QList<core::CatalogEntry> entries = all;
    const auto rank = [](const core::CatalogEntry& entry) {
        const qsizetype at = kFirst.indexOf(entry.dictId);
        return at < 0 ? kFirst.size() : at;
    };
    std::ranges::stable_sort(entries, {}, rank);
    if (entries.size() > kCards) {
        entries.resize(kCards);
    }
    return entries;
}

} // namespace

FirstRunPanel::FirstRunPanel(services::DictionaryManager& manager, QWidget* parent)
    : QWidget(parent)
    , m_manager(manager)
    , m_pace(new DownloadPace(manager, this))
    , m_pane(new StatePane(this))
{
    setFocusPolicy(Qt::TabFocus); // where the keyboard starts while the search rests
    setObjectName(u"firstRun"_s);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_pane);
    connect(&m_manager, &services::DictionaryManager::catalogChanged, this, &FirstRunPanel::rebuild);
    connect(&m_manager, &services::DictionaryManager::catalogFailed, this, [this](const QString& reason) {
        if (m_cards.isEmpty()) {
            showFailure(reason);
        }
    });
    connect(&m_manager, &services::DictionaryManager::downloadChanged, this,
            [this](const services::DownloadStatus& status) { refreshCard(status.dictId); });
    connect(&m_manager, &services::DictionaryManager::downloadsChanged, this, [this] {
        for (const QString& dictId : m_cards.keys()) {
            refreshCard(dictId);
        }
    });
    rebuild();
    m_manager.refreshCatalog(false);
}

FirstRunPanel::~FirstRunPanel() = default;

void FirstRunPanel::showFailure(const QString& reason)
{
    tk::ui::EmptyState* failed = m_pane->showMessage(
        u"circle-alert"_s, tr("Could not get the list of dictionaries"),
        reason + u' ' + tr("Dictionaries download once and then work offline."), tk::ui::EmptyKind::Failed);
    QPushButton* again = tk::ui::button(tr("Try again"), tk::ui::Kind::Primary, tk::ui::Size::Default,
                                        u"refresh-cw"_s, failed);
    again->setObjectName(u"firstRunRetry"_s);
    connect(again, &QPushButton::clicked, this, [this] {
        m_manager.refreshCatalog(true);
        rebuild();
    });
    failed->addAction(again);
}

void FirstRunPanel::rebuild()
{
    m_cards.clear();
    const QList<core::CatalogEntry> entries = suggested(m_manager.catalog().dictionaries);
    if (entries.isEmpty()) {
        m_pane->showLoading(tr("Looking for dictionaries..."));
        return;
    }
    m_pane->showMessage(u"library"_s, tr("Add your first dictionary"),
                        tr("Dictionaries download once and then work offline."));
    auto* extra = new QWidget;
    auto* column = new QVBoxLayout(extra);
    column->setContentsMargins(tk::ui::pad::page(), tk::ui::gap::groups(), tk::ui::pad::page(),
                               tk::ui::pad::page());
    column->setSpacing(tk::ui::gap::groups());
    // Stretches rather than an alignment: aligned, the words would not get the height they wrap to.
    auto* middle = new QHBoxLayout;
    middle->addStretch(1);
    middle->addWidget(buildCards(entries), kCardsStretch);
    middle->addStretch(1);
    column->addLayout(middle);
    QPushButton* browse = tk::ui::button(tr("Browse all dictionaries"), tk::ui::Kind::Default,
                                         tk::ui::Size::Default, u"library"_s, extra);
    browse->setObjectName(u"browseAll"_s);
    browse->setToolTip(
        tk::ui::tipWithKey(tr("All %1 dictionaries, by language")
                               .arg(QLocale().toString(m_manager.catalog().dictionaries.size())),
                           shortcutSequences(u"dictionaries"_s).value(0)));
    connect(browse, &QPushButton::clicked, this, &FirstRunPanel::browseRequested);
    column->addWidget(browse, 0, Qt::AlignHCenter);
    m_pane->setExtra(extra);
    for (const core::CatalogEntry& entry : entries) {
        refreshCard(entry.dictId);
    }
}

QWidget* FirstRunPanel::buildCards(const QList<core::CatalogEntry>& entries)
{
    auto* cards = new QWidget;
    cards->setMaximumWidth((static_cast<int>(entries.size()) * tk::ui::scaled(kCardWidth)) +
                           (kCards * tk::ui::gap::groups()));
    auto* row = new QHBoxLayout(cards);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(tk::ui::gap::groups() + tk::ui::gap::small());
    const QLocale locale;
    for (const core::CatalogEntry& entry : entries) {
        auto* card = new tk::ui::Card(cards);
        card->setObjectName(u"firstRunCard_"_s + entry.dictId);
        card->setMaximumWidth(tk::ui::scaled(kCardWidth));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        QVBoxLayout* column = card->body();
        column->setSpacing(tk::ui::gap::small());
        auto* name = new tk::ui::ElidedLabel(shortName(entry.name), card);
        tk::ui::setRole(name, tk::ui::Role::BodyStrong);
        column->addWidget(name);
        const auto line = [&](const QString& text) {
            QLabel* words = tk::ui::label(text, tk::ui::Role::Small, tk::ui::Tone::Muted, card);
            words->setWordWrap(true);
            column->addWidget(words);
        };
        line(tr("%1, %2 entries").arg(core::providerName(entry), locale.toString(entry.entryCount)));
        line(
            tr("%1 download, %2 on disk").arg(sizeText(entry.sizeCompressed), sizeText(entry.sizeInstalled)));
        column->addStretch(1);
        row->addWidget(card, 1);
        m_cards.insert(entry.dictId, {.entry = entry, .foot = nullptr, .column = column});
    }
    return cards;
}

void FirstRunPanel::refreshCard(const QString& dictId)
{
    const auto it = m_cards.find(dictId);
    if (it == m_cards.end()) {
        return;
    }
    const QList<services::DownloadStatus> downloads = m_manager.downloads();
    const auto found = std::ranges::find(downloads, dictId, &services::DownloadStatus::dictId);
    const services::DownloadStatus* status = found != downloads.end() ? &*found : nullptr;
    if (status != nullptr && status->state == services::DownloadStatus::Downloading && it->foot != nullptr) {
        if (auto* progress = it->foot->findChild<tk::ui::ProgressLine*>(); progress != nullptr) {
            showProgress(progress, *status); // only the progress moves; Cancel stays under the pointer
            return;
        }
    }
    if (it->foot != nullptr) {
        it->foot->hide();
        it->foot->setObjectName({});
        it->foot->deleteLater(); // later: its button may be what asked for this
    }
    it->foot = buildFoot(it->entry, status);
    it->column->addWidget(it->foot);
    it->foot->show();
}

QWidget* FirstRunPanel::buildFoot(const core::CatalogEntry& entry, const services::DownloadStatus* status)
{
    using Status = services::DownloadStatus;
    auto* foot = new QWidget;
    foot->setObjectName(u"firstRunFoot_"_s + entry.dictId);
    foot->setMinimumHeight(tk::ui::scaled(kFootHeight) + tk::ui::gap::items());
    auto* row = new QHBoxLayout(foot);
    row->setContentsMargins(0, tk::ui::gap::items(), 0, 0);
    row->setSpacing(tk::ui::gap::related());
    if (status == nullptr) {
        const bool kept = m_manager.keptBytes(entry) > 0;
        row->addWidget(downloadButton(entry, kept ? tr("Continue") : tr("Download"), u"download"_s,
                                      tr("Download %1").arg(entry.name)));
    } else if (status->state == Status::Failed) {
        auto* column = new QVBoxLayout;
        column->setSpacing(tk::ui::gap::related());
        column->addWidget(new tk::ui::StatusLine(tk::ui::State::Error, status->error, {}, foot));
        column->addWidget(
            downloadButton(entry, tr("Try again"), u"refresh-cw"_s, tr("Download %1 again").arg(entry.name)));
        row->addLayout(column, 1);
    } else if (status->state == Status::Installing) {
        row->addWidget(tk::ui::busyLine(tr("Installing..."), false, foot));
        row->addStretch(1);
    } else {
        if (status->state == Status::Waiting) {
            row->addWidget(tk::ui::busyLine(tr("Waiting..."), false, foot), 1);
        } else {
            auto* progress = new tk::ui::ProgressLine({}, foot);
            showProgress(progress, *status);
            row->addWidget(progress, 1);
        }
        QToolButton* cancel = tk::ui::iconButton(u"x"_s, tr("Cancel the download"), {}, tk::ui::Kind::Flat,
                                                 tk::ui::Size::Small, foot);
        cancel->setObjectName(u"firstRunCancel_"_s + entry.dictId);
        connect(cancel, &QToolButton::clicked, this,
                [this, dictId = entry.dictId] { m_manager.cancel(dictId); });
        row->addWidget(cancel);
    }
    return foot;
}

QPushButton* FirstRunPanel::downloadButton(const core::CatalogEntry& entry, const QString& text,
                                           const QString& icon, const QString& tip)
{
    QPushButton* button = tk::ui::button(text, tk::ui::Kind::Default, tk::ui::Size::Default, icon);
    button->setObjectName(u"firstRunDownload_"_s + entry.dictId);
    button->setToolTip(tip);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(button, &QPushButton::clicked, this, [this, entry] { m_manager.install(entry); });
    return button;
}

void FirstRunPanel::showProgress(tk::ui::ProgressLine* line, const services::DownloadStatus& status) const
{
    line->setWords(amountText(status.received, status.total));
    line->setCount(m_pace->timeLeft(status));
    line->setFraction(
        status.total > 0 ? static_cast<double>(status.received) / static_cast<double>(status.total) : 0.0);
}

} // namespace omnidict::ui
