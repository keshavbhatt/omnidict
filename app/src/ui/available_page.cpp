#include "ui/available_page.h"

#include "core/settings.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/icons.h"
#include "tk/ui/lists.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/download_pace.h"
#include "ui/free_limit.h"
#include "ui/sheets.h"
#include "ui/state_pane.h"

#include <QComboBox>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <optional>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

/// Rows built at once, enough to fill the sheet; the rest follow in batches between event-loop
/// turns, so the sheet shows and scrolls while they are made.
constexpr int kFirstRows = 30;
constexpr int kRowsPerBatch = 60;
constexpr int kTypingPauseMs = 150;
constexpr int kEntriesColumn = 104;
constexpr int kSizeColumn = 56;
constexpr int kActionColumn = 104;
constexpr int kNarrowWidth = 600; ///< below it the entries column goes
constexpr int kLanguagesVisible = 12;

/// A language's English name, as the dictionary names in the list spell it ("Dhivehi" in
/// "Dhivehi - English"): the catalogue's name (schema 3), else Qt's English name for the code,
/// else the code itself, capitalised. No native names: a script with no installed font showed
/// empty boxes, and looking for a font that has it cost half a second on every opening.
QString languageLabel(const QString& code, const QString& catalogueName)
{
    QString name = catalogueName;
    if (name.isEmpty()) {
        const QLocale::Language language = QLocale(code).language();
        if (language != QLocale::C && language != QLocale::AnyLanguage) {
            name = QLocale::languageToString(language);
        }
    }
    if (name.isEmpty()) {
        name = code;
    }
    if (!name.isEmpty()) {
        name[0] = name.at(0).toUpper();
    }
    return name;
}

using Choice = std::pair<QString, QString>; // the words, then what they stand for

/// Fills a filter with "Any", then `choices` by name, and goes back to what was chosen.
void fill(QComboBox* combo, const QString& any, QList<Choice> choices)
{
    const QSignalBlocker blocker(combo);
    const QString chosen = combo->currentData().toString();
    std::ranges::sort(
        choices, [](const Choice& a, const Choice& b) { return a.first.localeAwareCompare(b.first) < 0; });
    combo->clear();
    combo->addItem(any, QString());
    for (const auto& [words, data] : std::as_const(choices)) {
        combo->addItem(words, data);
    }
    combo->setCurrentIndex(std::max(0, combo->findData(chosen)));
    tk::ui::fitToPanel(combo);
}

QList<Choice> languages(const QHash<QString, QString>& names)
{
    QList<Choice> choices;
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
        if (!it.key().isEmpty()) {
            choices.append({languageLabel(it.key(), it.value()), it.key()});
        }
    }
    return choices;
}

QLabel* columnLabel(const QString& text, int width, QWidget* parent)
{
    auto* label = new tk::ui::NumberLabel(text, tk::ui::Role::Small, parent);
    tk::ui::setTone(label, tk::ui::Tone::Muted);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setMinimumWidth(tk::ui::scaled(width));
    return label;
}

void emptyLayout(QLayout* layout)
{
    while (const QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget(); widget != nullptr) {
            widget->hide();
            widget->setObjectName({}); // not found again while it waits to go
            widget->deleteLater();     // later: it may be the button that asked for this
        }
        delete item;
    }
}

} // namespace

AvailablePage::AvailablePage(services::DictionaryManager& manager, core::Settings& settings, QWidget* parent)
    : QWidget(parent)
    , m_manager(manager)
    , m_settings(settings)
    , m_pace(new DownloadPace(manager, this))
    , m_filters(buildFilters())
    , m_freeNote(new tk::ui::StatusLine(
          tk::ui::State::Note,
          tr("Free searches one dictionary at a time, so a new one is installed switched off."), {}, this))
    , m_stack(new QStackedWidget(this))
    , m_scroll(new QScrollArea(m_stack))
    , m_list(new QWidget(m_scroll))
    , m_blocks(tk::ui::listColumn(m_list))
    , m_state(new StatePane(m_stack))
    , m_catalogShown(manager.catalog().dictionaries)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    const int side = tk::ui::pad::sheet();
    m_filters->setContentsMargins(side, 0, side, 0);
    m_freeNote->setContentsMargins(side, 0, side, 0);
    m_freeNote->setObjectName(u"freeNote"_s);
    m_freeNote->hide();
    column->addWidget(m_filters);
    column->addWidget(m_freeNote);
    column->addWidget(m_stack, 1);

    m_scroll->setObjectName(u"availableList"_s);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const int rowSide = side - tk::ui::pad::row();
    m_blocks->setContentsMargins(rowSide, 0, rowSide, tk::ui::gap::items());
    m_blocks->addStretch(1);
    m_scroll->setWidget(m_list);
    m_stack->addWidget(m_scroll);
    m_state->setObjectName(u"availableState"_s);
    m_stack->addWidget(m_state);

    connect(&m_manager, &services::DictionaryManager::catalogChanged, this, &AvailablePage::onCatalogChanged);
    connect(&m_manager, &services::DictionaryManager::downloadChanged, this,
            [this](const services::DownloadStatus& status) { refreshRow(status.dictId); });
    connect(&m_manager, &services::DictionaryManager::downloadsChanged, this, &AvailablePage::refreshAllRows);
    connect(&m_manager, &services::DictionaryManager::installed, this, [this](const QString& dictId) {
        m_justInstalled.insert(dictId, m_pendingVersion.take(dictId));
        refreshRow(dictId);
    });
    connect(&m_manager, &services::DictionaryManager::removed, this, [this](const QString& dictId) {
        m_justInstalled.remove(dictId);
        m_pendingVersion.remove(dictId);
        refreshRow(dictId);
    });
    connect(&m_settings, &core::Settings::dictionaryPreferencesChanged, this, [this] {
        if (isFree()) {
            refreshAllRows(); // which one is in use changed
        }
    });
    refreshFilters();
    rebuild();
}

AvailablePage::~AvailablePage() = default;

QWidget* AvailablePage::buildFilters()
{
    auto* filters = new QWidget(this);
    auto* column = new QVBoxLayout(filters);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::related());
    m_search = tk::ui::searchField(tr("Search by name"), {}, filters);
    m_search->setObjectName(u"availableFilter"_s);
    column->addWidget(m_search);
    // One rebuild when typing pauses, not one for every key (hundreds of rows each time).
    auto* pause = new QTimer(this);
    pause->setSingleShot(true);
    pause->setInterval(kTypingPauseMs);
    connect(pause, &QTimer::timeout, this, &AvailablePage::rebuild);
    connect(m_search, &QLineEdit::textChanged, pause, qOverload<>(&QTimer::start));
    auto* row = new QHBoxLayout;
    row->setSpacing(tk::ui::gap::related());
    m_from = addFilter(row, tr("From"), u"fromLanguage"_s);
    m_to = addFilter(row, tr("To"), u"toLanguage"_s);
    m_provider = addFilter(row, tr("Provider"), u"provider"_s);
    column->addLayout(row);
    return filters;
}

QComboBox* AvailablePage::addFilter(QHBoxLayout* row, const QString& label, const QString& name) const
{
    tk::ui::Field* field = tk::ui::Field::combo(label);
    QComboBox* combo = field->comboBox();
    combo->setObjectName(name);
    combo->setMaxVisibleItems(kLanguagesVisible);
    connect(combo, &QComboBox::currentIndexChanged, this, &AvailablePage::rebuild);
    row->addWidget(field, 1);
    return combo;
}

void AvailablePage::clearFilters()
{
    {
        const QSignalBlocker from(m_from);
        const QSignalBlocker to(m_to);
        const QSignalBlocker provider(m_provider);
        for (QComboBox* combo : {m_from, m_to, m_provider}) {
            combo->setCurrentIndex(0);
        }
        m_search->clear();
    }
    rebuild();
    m_search->setFocus();
}

void AvailablePage::refreshFilters()
{
    // Code to the catalogue's English name for it (empty for older bundles).
    QHash<QString, QString> sources;
    QHash<QString, QString> targets;
    QHash<QString, int> counts;
    for (const core::CatalogEntry& entry : m_manager.catalog().dictionaries) {
        if (sources.value(entry.sourceLang).isEmpty()) {
            sources.insert(entry.sourceLang, entry.sourceLangName);
        }
        if (targets.value(entry.targetLang).isEmpty()) {
            targets.insert(entry.targetLang, entry.targetLangName);
        }
        ++counts[core::providerName(entry)];
    }
    fill(m_from, tr("Any language"), languages(sources));
    fill(m_to, tr("Any language"), languages(targets));
    QList<Choice> providers;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        providers.append({u"%1 (%2)"_s.arg(it.key()).arg(it.value()), it.key()});
    }
    fill(m_provider, tr("Any"), providers);
}

bool AvailablePage::matchesFilters(const core::CatalogEntry& entry) const
{
    const QString text = m_search->text().trimmed();
    const QString from = m_from->currentData().toString();
    const QString to = m_to->currentData().toString();
    const QString provider = m_provider->currentData().toString();
    return (text.isEmpty() || entry.name.contains(text, Qt::CaseInsensitive)) &&
           (from.isEmpty() || entry.sourceLang == from) && (to.isEmpty() || entry.targetLang == to) &&
           (provider.isEmpty() || core::providerName(entry) == provider);
}

void AvailablePage::setInstalled(const QList<services::DictionaryInfo>& installed)
{
    m_installed = installed;
    m_justInstalled.clear(); // the dictionaries really open are now what counts
    m_freeNote->setVisible(isFree() && !m_installed.isEmpty() && hasCatalogue());
    refreshAllRows();
}

void AvailablePage::setProStatus(services::ProStatus* pro)
{
    if (m_pro != nullptr) {
        disconnect(m_pro, nullptr, this, nullptr);
    }
    m_pro = pro;
    const auto show = [this] {
        m_freeNote->setVisible(isFree() && !m_installed.isEmpty() && hasCatalogue());
        refreshAllRows();
    };
    if (pro != nullptr) {
        connect(pro, &services::ProStatus::statusChanged, this, show);
    }
    show();
}

bool AvailablePage::isFree() const
{
    const services::ProStatus* pro = m_pro.data();
    return pro != nullptr && !pro->hasPro();
}

void AvailablePage::setFailure(const QString& reason)
{
    m_failure = reason;
    refreshState();
}

bool AvailablePage::hasCatalogue() const
{
    return !m_manager.catalog().dictionaries.isEmpty();
}

void AvailablePage::onCatalogChanged()
{
    m_failure.clear();
    // The read on opening usually brings the catalogue already shown: rebuilding hundreds of
    // rows for it would only make the list flicker.
    if (m_manager.catalog().dictionaries != m_catalogShown) {
        m_catalogShown = m_manager.catalog().dictionaries;
        refreshFilters();
        rebuild();
    } else {
        refreshState();
    }
}

void AvailablePage::refreshState()
{
    const bool listed = hasCatalogue();
    m_filters->setVisible(listed);
    m_freeNote->setVisible(listed && isFree() && !m_installed.isEmpty());
    if (listed && m_shownCount > 0) {
        m_stack->setCurrentWidget(m_scroll);
        return;
    }
    m_stack->setCurrentWidget(m_state);
    if (listed) {
        const QString text = m_search->text().trimmed();
        tk::ui::EmptyState* none =
            m_state->showMessage(u"search"_s,
                                 text.isEmpty() ? tr("No dictionary matches these filters")
                                                : tr("No dictionary matches \"%1\"").arg(text),
                                 tr("Try another name, or set From and To to Any language."));
        QPushButton* clear =
            tk::ui::button(tr("Clear the filters"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, none);
        clear->setObjectName(u"clearFilters"_s);
        connect(clear, &QPushButton::clicked, this, &AvailablePage::clearFilters);
        none->addAction(clear);
    } else if (!m_failure.isEmpty() && !m_manager.isRefreshingCatalog()) {
        tk::ui::EmptyState* failed = m_state->showMessage(
            u"circle-alert"_s, tr("Could not read the catalogue"),
            m_failure + u' ' + tr("The dictionaries you have keep working."), tk::ui::EmptyKind::Failed);
        QPushButton* again = tk::ui::button(tr("Try again"), tk::ui::Kind::Default, tk::ui::Size::Default,
                                            u"refresh-cw"_s, failed);
        again->setObjectName(u"tryAgainButton"_s);
        connect(again, &QPushButton::clicked, this, &AvailablePage::retryRequested);
        failed->addAction(again);
    } else {
        m_state->showLoading(tr("Reading the catalogue..."));
    }
}

void AvailablePage::rebuild()
{
    QList<core::CatalogEntry> shown;
    for (const core::CatalogEntry& entry : m_manager.catalog().dictionaries) {
        if (matchesFilters(entry)) {
            shown << entry;
        }
    }
    std::ranges::sort(shown, [](const core::CatalogEntry& a, const core::CatalogEntry& b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    m_shownCount = shown.size();
    refreshState();
    Q_EMIT shownCountChanged();

    ++m_generation; // batches still pending from an earlier rebuild stop
    m_stale = !isVisible();
    if (m_stale) {
        return; // hundreds of rows take a noticeable moment: only once the page shows
    }
    // Keep the reader's place: a filter or a new catalogue must not jump to the top.
    m_keepPosition = m_scroll->verticalScrollBar()->value();
    m_placedPosition = m_keepPosition;
    m_list->setUpdatesEnabled(false);
    m_rows.clear();
    while (m_blocks->count() > 1) {
        const QLayoutItem* const item = m_blocks->takeAt(0);
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    m_toBuild = std::move(shown);
    m_built = 0;
    appendRows(kFirstRows);
    m_list->setUpdatesEnabled(true);
    scheduleBatch();
}

void AvailablePage::appendRows(qsizetype count)
{
    const qsizetype end = std::min(m_toBuild.size(), m_built + count);
    if (m_built >= end) {
        return;
    }
    // Each batch in a block of its own: the blocks already placed keep their geometry, so a
    // batch lays out its own rows instead of every row built so far.
    auto* block = new QWidget(m_list);
    QVBoxLayout* column = tk::ui::listColumn(block);
    for (; m_built < end; ++m_built) {
        column->addWidget(buildRow(m_toBuild.at(m_built)));
    }
    m_blocks->insertWidget(m_blocks->count() - 1, block);
}

void AvailablePage::scheduleBatch()
{
    // After the rows built so far are laid out (the next pass), put the reader back where they
    // were, unless they have scrolled since; then build the next batch.
    QTimer::singleShot(0, this, [this, generation = m_generation] {
        if (generation != m_generation) {
            return; // a newer rebuild took over
        }
        QScrollBar* bar = m_scroll->verticalScrollBar();
        if (bar->value() == m_placedPosition) {
            bar->setValue(m_keepPosition);
            m_placedPosition = bar->value();
        }
        if (m_built >= m_toBuild.size()) {
            m_toBuild.clear();
            return;
        }
        appendRows(kRowsPerBatch);
        scheduleBatch();
    });
}

QWidget* AvailablePage::buildRow(const core::CatalogEntry& entry)
{
    auto* row = new tk::ui::ListRow(shortName(entry.name));
    row->setObjectName(u"availableRow_"_s + entry.dictId);
    row->setMinimumHeight(0); // the height of its two lines, not the one-line least of ListRow
    auto* columns = new QWidget(row);
    auto* line = new QHBoxLayout(columns);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(tk::ui::gap::items());
    QLabel* entries =
        columnLabel(tr("%1 entries").arg(QLocale().toString(entry.entryCount)), kEntriesColumn, columns);
    entries->setObjectName(u"entryCount_"_s + entry.dictId);
    entries->setVisible(!m_narrow);
    line->addWidget(entries);
    QLabel* size = columnLabel(sizeText(entry.sizeCompressed), kSizeColumn, columns);
    size->setToolTip(tr("The download; about %1 on disk").arg(sizeText(entry.sizeInstalled)));
    line->addWidget(size);
    auto* action = new QWidget(columns);
    action->setMinimumWidth(tk::ui::scaled(kActionColumn));
    auto* actions = new QHBoxLayout(action);
    actions->setContentsMargins(0, 0, 0, 0);
    actions->setSpacing(tk::ui::gap::small());
    line->addWidget(action);
    row->addAction(columns);
    m_rows.insert(entry.dictId, {.row = row, .entries = entries, .action = actions, .entry = entry});
    refreshRow(entry.dictId);
    return row;
}

void AvailablePage::refreshAllRows()
{
    for (const QString& dictId : m_rows.keys()) {
        refreshRow(dictId);
    }
}

void AvailablePage::refreshRow(const QString& dictId)
{
    const auto it = m_rows.constFind(dictId);
    if (it == m_rows.cend()) {
        return; // filtered out, or not built yet
    }
    const QList<services::DownloadStatus> downloads = m_manager.downloads();
    const auto status = std::ranges::find_if(
        downloads, [&](const services::DownloadStatus& each) { return each.dictId == dictId; });
    if (status == downloads.end()) {
        emptyLayout(it->action);
        it->action->addStretch(1);
        showIdle(it->row, it->action, it->entry);
        return;
    }
    if (status->state == services::DownloadStatus::Downloading && it->row->property("downloading").toBool()) {
        // Progress within one download: only the words move, the Cancel button stays.
        const QString words = m_pace->words(*status, false);
        it->row->setBusy(m_narrow ? words : tr("Downloading, %1").arg(words));
        return;
    }
    emptyLayout(it->action);
    it->action->addStretch(1);
    showDownload(it->row, it->action, *status);
}

void AvailablePage::showDownload(tk::ui::ListRow* row, QHBoxLayout* action,
                                 const services::DownloadStatus& status)
{
    using Status = services::DownloadStatus;
    const core::CatalogEntry entry = m_rows.value(status.dictId).entry;
    row->setProperty("downloading", status.state == Status::Downloading);
    row->setNote(core::providerName(entry));
    row->setBusy({});
    QWidget* holder = action->parentWidget();
    switch (status.state) {
    case Status::Waiting:
        action->addWidget(tk::ui::badge(tr("Waiting"), tk::ui::BadgeKind::Neutral, holder));
        addCancel(action, status.dictId);
        break;
    case Status::Downloading: {
        const QString words = m_pace->words(status, false);
        row->setBusy(m_narrow ? words : tr("Downloading, %1").arg(words));
        addCancel(action, status.dictId);
        break;
    }
    case Status::Installing:
        action->addWidget(tk::ui::busyLine(tr("Installing..."), false, holder));
        break;
    case Status::Failed:
        row->setNote(status.resumable && status.received > 0
                         ? status.error + u' ' +
                               tr("Trying again carries on from %1.").arg(sizeText(status.received))
                         : status.error,
                     tk::ui::State::Error, true);
        addButton(action, tr("Try again"), u"retryButton_"_s + status.dictId,
                  tr("Download %1 again").arg(entry.name), [this, entry] { download(entry); });
        break;
    }
}

void AvailablePage::showIdle(tk::ui::ListRow* row, QHBoxLayout* action, const core::CatalogEntry& entry)
{
    row->setProperty("downloading", false);
    row->setBusy({});
    const QString installed = installedVersion(entry.dictId);
    const QString name = shortName(entry.name);
    const auto get = [this, entry] { download(entry); };
    if (installed.isEmpty()) {
        const qint64 kept = m_manager.keptBytes(entry);
        if (kept > 0) {
            row->setNote(tr("%1 downloaded before it stopped.").arg(amountText(kept, entry.sizeCompressed)));
            addButton(action, tr("Continue"), u"downloadButton_"_s + entry.dictId,
                      tr("Download the rest of %1").arg(name), get);
            return;
        }
        row->setNote(core::providerName(entry));
        addButton(action, tr("Download"), u"downloadButton_"_s + entry.dictId,
                  tr("Download %1: %2, about %3 on disk")
                      .arg(entry.name, sizeText(entry.sizeCompressed), sizeText(entry.sizeInstalled)),
                  get);
        return;
    }
    row->setNote(core::providerName(entry));
    if (core::compareVersions(installed, entry.version) < 0) {
        addButton(action, tr("Update"), u"availableUpdateButton_"_s + entry.dictId,
                  tr("Update %1 to version %2").arg(name, entry.version), get);
        return;
    }
    if (isFree() && m_settings.disabledDictionaries().contains(entry.dictId)) {
        row->setNote(tr("Installed, switched off: Free searches one at a time."));
        addButton(action, tr("Use this one"), u"useButton_"_s + entry.dictId,
                  tr("Search %1; the one in use is switched off").arg(name),
                  [this, dictId = entry.dictId] { useInstead(dictId); });
        return;
    }
    QWidget* holder = action->parentWidget();
    action->addWidget(new tk::ui::Icon(u"check"_s, tk::ui::Tone::Success, tk::ui::size::icon(), holder));
    action->addWidget(tk::ui::label(tr("Installed"), tk::ui::Role::Small, tk::ui::Tone::Success, holder));
}

void AvailablePage::addButton(QHBoxLayout* action, const QString& text, const QString& name,
                              const QString& tip, const std::function<void()>& act)
{
    QPushButton* button =
        tk::ui::button(text, tk::ui::Kind::Default, tk::ui::Size::Small, {}, action->parentWidget());
    button->setObjectName(name);
    button->setToolTip(tip);
    connect(button, &QPushButton::clicked, this, act);
    action->addWidget(button);
}

void AvailablePage::addCancel(QHBoxLayout* action, const QString& dictId)
{
    QToolButton* cancel = tk::ui::iconButton(u"x"_s, tr("Cancel the download"), {}, tk::ui::Kind::Flat,
                                             tk::ui::Size::Small, action->parentWidget());
    cancel->setObjectName(u"cancelButton_"_s + dictId);
    connect(cancel, &QToolButton::clicked, this, [this, dictId] { m_manager.cancel(dictId); });
    action->addWidget(cancel);
}

void AvailablePage::download(const core::CatalogEntry& entry)
{
    m_pendingVersion.insert(entry.dictId, entry.version);
    m_manager.install(entry);
}

void AvailablePage::useInstead(const QString& dictId)
{
    QStringList disabled;
    for (const services::DictionaryInfo& info : std::as_const(m_installed)) {
        if (info.dictId != dictId) {
            disabled << info.dictId;
        }
    }
    m_settings.setDisabledDictionaries(disabled);
}

QString AvailablePage::installedVersion(const QString& dictId) const
{
    if (const auto it = m_justInstalled.constFind(dictId); it != m_justInstalled.cend()) {
        return it.value();
    }
    for (const services::DictionaryInfo& info : m_installed) {
        if (info.dictId == dictId) {
            return info.version;
        }
    }
    return {};
}

void AvailablePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_stale) {
        rebuild();
    }
}

void AvailablePage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fitColumns();
}

void AvailablePage::fitColumns()
{
    const bool narrow = width() < tk::ui::scaled(kNarrowWidth);
    if (narrow == m_narrow) {
        return;
    }
    m_narrow = narrow;
    for (const Row& row : std::as_const(m_rows)) {
        row.entries->setVisible(!narrow);
    }
}

} // namespace omnidict::ui
