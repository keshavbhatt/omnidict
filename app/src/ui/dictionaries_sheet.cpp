#include "ui/dictionaries_sheet.h"

#include "core/settings.h"
#include "services/dictionary_manager.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/available_page.h"
#include "ui/free_limit.h"
#include "ui/installed_page.h"
#include "ui/pro_prompt.h"
#include "ui/sheets.h"

#include <QDateTime>
#include <QEvent>
#include <QFileInfo>
#include <QLocale>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
constexpr int kWidth = 720;
constexpr int kHeight = 560;
constexpr int kLeastPages = 160;
constexpr int kConfirmWidth = 440;
} // namespace

DictionariesSheet::DictionariesSheet(services::DictionaryManager& manager, core::Settings& settings,
                                     const QList<services::DictionaryInfo>& installed,
                                     const QString& dictionariesRoot, QWidget* parent)
    : Sheet(tr("Dictionaries"), parent, tk::ui::SheetWidth::Large)
    , m_manager(manager)
    , m_settings(settings)
    , m_tabs(new tk::ui::Tabs({tr("Installed"), tr("Available")}, this))
    , m_pages(new QStackedWidget(this))
    , m_installed(new InstalledPage(manager, settings, dictionariesRoot, m_pages))
    , m_available(new AvailablePage(manager, settings, m_pages))
{
    setObjectName(u"dictionariesSheet"_s);
    setWidthPx(kWidth);
    m_tabs->setObjectName(u"dictionariesTabs"_s);
    // The lists run to the sheet's edge, where their scroll bar belongs; the rest is inset.
    const int side = tk::ui::pad::sheet();
    QMargins margins = body()->contentsMargins();
    margins.setLeft(0);
    margins.setRight(0);
    margins.setBottom(0);
    body()->setContentsMargins(margins);
    auto* tabs = new QHBoxLayout;
    tabs->setContentsMargins(side, 0, side, 0);
    tabs->addWidget(m_tabs, 1);
    body()->addLayout(tabs);
    m_pages->addWidget(m_installed);
    m_pages->addWidget(m_available);
    body()->addWidget(m_pages);
    m_pages->setFixedHeight(tk::ui::scaled(kLeastPages)); // fitInto() gives it the rest
    buildFoot();

    connect(m_tabs, &tk::ui::Tabs::currentChanged, this, [this](int index) {
        m_pages->setCurrentIndex(index);
        refreshFoot();
    });
    connect(m_installed, &InstalledPage::browseRequested, this, [this] { showTab(Available); });
    connect(m_installed, &InstalledPage::removeAsked, this, &DictionariesSheet::askToRemove);
    connect(m_installed, &InstalledPage::proAsked, this, &DictionariesSheet::askForPro);
    connect(m_available, &AvailablePage::shownCountChanged, this, &DictionariesSheet::refreshFoot);
    connect(m_available, &AvailablePage::retryRequested, this, &DictionariesSheet::refreshCatalogue);
    connect(&m_manager, &services::DictionaryManager::catalogChanged, this, [this] {
        m_installed->refresh(); // a newer version may have come
        onCatalogueRead({});
    });
    connect(&m_manager, &services::DictionaryManager::catalogFailed, this,
            &DictionariesSheet::onCatalogueRead);

    setInstalled(installed);
    m_manager.refreshCatalog(false);
    refreshFoot();
}

DictionariesSheet::~DictionariesSheet() = default;

void DictionariesSheet::fitInto(int wanted, int room)
{
    const int around = wanted - m_pages->minimumHeight();
    const int pages = std::min(tk::ui::scaled(kHeight), room) - around;
    m_pages->setFixedHeight(std::max(tk::ui::scaled(kLeastPages), pages));
}

void DictionariesSheet::buildFoot()
{
    setCloseFoot();
    m_checkUpdates = tk::ui::button(tr("Check for updates"), tk::ui::Kind::Default, tk::ui::Size::Default,
                                    u"refresh-cw"_s, this);
    m_checkUpdates->setObjectName(u"checkUpdatesButton"_s);
    m_checkUpdates->setToolTip(tr("Look for newer versions of your dictionaries"));
    tk::ui::setBusyWords(m_checkUpdates, tr("Checking..."));
    connect(m_checkUpdates, &QPushButton::clicked, this, &DictionariesSheet::checkForUpdates);
    addFootLead(m_checkUpdates);
    m_refresh =
        tk::ui::button(tr("Refresh"), tk::ui::Kind::Default, tk::ui::Size::Default, u"refresh-cw"_s, this);
    m_refresh->setObjectName(u"refreshCatalogButton"_s);
    m_refresh->setToolTip(tk::ui::tipWithKey(tr("Read the catalogue again"), QKeySequence(Qt::Key_F5)));
    tk::ui::setBusyWords(m_refresh, tr("Refreshing..."));
    connect(m_refresh, &QPushButton::clicked, this, &DictionariesSheet::refreshCatalogue);
    addFootLead(m_refresh);
    auto* key = new QShortcut(QKeySequence(Qt::Key_F5), this);
    key->setContext(Qt::WidgetWithChildrenShortcut);
    connect(key, &QShortcut::activated, this, &DictionariesSheet::refreshCatalogue);
    footLine()->setObjectName(u"dictionariesFootLine"_s);
}

void DictionariesSheet::setInstalled(const QList<services::DictionaryInfo>& installed)
{
    m_installed->setInstalled(installed);
    m_available->setInstalled(installed);
    refreshTabs();
    refreshFoot();
}

void DictionariesSheet::setProStatus(services::ProStatus* pro)
{
    m_pro = pro;
    m_installed->setProStatus(pro);
    m_available->setProStatus(pro);
}

void DictionariesSheet::showTab(Tab tab)
{
    m_tabs->setCurrent(tab);
    m_pages->setCurrentIndex(tab);
    refreshFoot();
}

void DictionariesSheet::refreshTabs()
{
    const QLocale locale;
    m_tabs->setTabText(Installed, tr("Installed (%1)").arg(locale.toString(m_installed->installed().size())));
    const qsizetype offered = m_manager.catalog().dictionaries.size();
    m_tabs->setTabText(Available,
                       offered == 0 ? tr("Available") : tr("Available (%1)").arg(locale.toString(offered)));
}

void DictionariesSheet::refreshFoot()
{
    if (m_refresh == nullptr) {
        return; // the pages are still being made
    }
    const bool busy = m_manager.isRefreshingCatalog();
    const bool available = m_pages->currentIndex() == Available;
    const bool failed = !m_failure.isEmpty() && !busy;
    m_checkUpdates->setVisible(!available && !m_installed->installed().isEmpty());
    tk::ui::setBusy(m_checkUpdates, m_check == Check::Running ? tr("Checking...") : QString());
    // With no catalogue the page itself says so and offers the next try.
    m_refresh->setVisible(available && (m_available->hasCatalogue() || busy));
    tk::ui::setBusy(m_refresh, busy ? tr("Refreshing...") : QString());
    if (!busy) {
        m_refresh->setText(failed ? tr("Try again") : tr("Refresh"));
    }

    if (available) {
        showCatalogueLine(failed);
    } else {
        showUpdatesLine();
    }
}

void DictionariesSheet::showUpdatesLine()
{
    const int updates = m_check == Check::Done ? m_installed->updateCount() : 0;
    if (m_installed->installed().isEmpty() || m_check == Check::None || m_check == Check::Running) {
        setFootLine(tk::ui::State::Note, {});
    } else if (m_check == Check::Failed) {
        setFootLine(tk::ui::State::Error, tr("Could not check. %1").arg(m_failure));
    } else if (updates > 0) {
        setFootLine(tk::ui::State::Note,
                    updates == 1 ? tr("1 update available") : tr("%1 updates available").arg(updates));
    } else {
        setFootLine(tk::ui::State::Success, tr("All dictionaries are up to date"));
    }
    footLine()->setIcon(updates > 0 ? u"download"_s : QString());
}

void DictionariesSheet::showCatalogueLine(bool failed)
{
    footLine()->setIcon({});
    const QDateTime read = m_manager.catalogFetchedAt();
    const QString ago = read.isValid() ? agoText(read.secsTo(QDateTime::currentDateTimeUtc())) : QString();
    if (!m_available->hasCatalogue()) {
        setFootLine(tk::ui::State::Note, {});
        return;
    }
    if (failed) {
        const QString age = ago.isEmpty() ? QString() : u' ' + tr("This list was read %1.").arg(ago);
        setFootLine(tk::ui::State::Error, tr("Could not refresh. %1").arg(m_failure) + age);
        return;
    }
    const QLocale locale;
    const qsizetype all = m_manager.catalog().dictionaries.size();
    const qsizetype shown = m_available->shownCount();
    QString words = all == 1 ? tr("1 dictionary") : tr("%1 dictionaries").arg(locale.toString(all));
    if (shown != all) {
        words = tr("%1 of %2 dictionaries").arg(locale.toString(shown), locale.toString(all));
    }
    if (!ago.isEmpty()) {
        words += tr(", updated %1").arg(ago);
    }
    setFootLine(tk::ui::State::Note, words);
    footLine()->setMarkShown(false);
}

void DictionariesSheet::checkForUpdates()
{
    m_check = Check::Running;
    m_manager.refreshCatalog(/*force=*/true);
    refreshFoot();
}

void DictionariesSheet::refreshCatalogue()
{
    if (m_manager.isRefreshingCatalog()) {
        return;
    }
    m_manager.refreshCatalog(/*force=*/true);
    m_available->setFailure({}); // "Reading the catalogue..." when there is none yet
    refreshFoot();
}

void DictionariesSheet::onCatalogueRead(const QString& failure)
{
    m_failure = failure;
    if (m_check == Check::Running) {
        m_check = failure.isEmpty() ? Check::Done : Check::Failed;
    }
    m_available->setFailure(failure);
    refreshTabs();
    refreshFoot();
}

QString DictionariesSheet::nameOf(const QString& dictId) const
{
    const QList<services::DictionaryInfo>& installed = m_installed->installed();
    const auto it = std::ranges::find_if(
        installed, [&](const services::DictionaryInfo& info) { return info.dictId == dictId; });
    return it != installed.end() ? shortName(it->name) : dictId;
}

void DictionariesSheet::askToRemove(const QString& dictId)
{
    const auto& installed = m_installed->installed();
    const auto it = std::ranges::find_if(
        installed, [&](const services::DictionaryInfo& info) { return info.dictId == dictId; });
    if (it == installed.end()) {
        return;
    }
    const qint64 freed = QFileInfo(it->path).size();
    auto* sheet = new Sheet(tr("Remove %1?").arg(nameOf(dictId)));
    sheet->setObjectName(u"confirmRemoveSheet"_s);
    sheet->setWidthPx(kConfirmWidth);
    sheet->body()->addWidget(new tk::ui::Paragraph(
        tr("This frees %1. Your favourites and recent words from it are kept, and it can "
           "be downloaded again at any time.")
            .arg(sizeText(freed)),
        sheet));
    const tk::ui::FootButtons foot = sheet->setFoot(tr("Remove dictionary"), tk::ui::Kind::Destructive);
    connect(foot.primary, &QPushButton::clicked, sheet, [this, sheet, dictId] {
        sheet->finish(true);
        m_manager.remove(dictId);
    });
    openSheetOver(sheet, this);
}

void DictionariesSheet::askForPro(const QString& dictId)
{
    if (m_pro == nullptr) {
        return;
    }
    QStringList others = free_limit::switchedOn(m_installed->installed(), m_settings.dictionaryOrder(),
                                                m_settings.disabledDictionaries());
    others.removeAll(dictId);
    auto* prompt = new DictionaryProPrompt(*m_pro, nameOf(others.value(0)), nameOf(dictId));
    const auto switchOn = [this, dictId](const QStringList& off) {
        QStringList disabled = m_settings.disabledDictionaries();
        disabled.removeAll(dictId);
        for (const QString& other : off) {
            if (!disabled.contains(other)) {
                disabled << other;
            }
        }
        m_settings.setDisabledDictionaries(disabled);
    };
    connect(prompt, &DictionaryProPrompt::swapChosen, this, [switchOn, others] { switchOn(others); });
    connect(prompt, &DictionaryProPrompt::nowPro, this, [switchOn] { switchOn({}); });
    connect(prompt, &DictionaryProPrompt::whatProAddsRequested, this,
            &DictionariesSheet::whatProAddsRequested);
    openSheetOver(prompt, this);
}

} // namespace omnidict::ui
