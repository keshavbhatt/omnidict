// The main window's sheets, Omnidict Pro in the window, the lines at its top, and quitting.

#include "core/settings.h"
#include "services/dictionary_manager.h"
#include "services/global_shortcuts.h"
#include "services/real_path.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/about_sheet.h"
#include "ui/account_sheet.h"
#include "ui/diagnostics.h"
#include "ui/dictionaries_sheet.h"
#include "ui/free_limit.h"
#include "ui/main_window.h"
#include "ui/pro_notice.h"
#include "ui/pro_prompt.h"
#include "ui/quick_lookup.h"
#include "ui/quick_lookup_key.h"
#include "ui/report_sheet.h"
#include "ui/settings_sheet.h"
#include "ui/sheets.h"
#include "ui/shortcut_list.h"
#include "ui/what_pro_adds_sheet.h"
#include "ui/whats_new_sheet.h"

#include <QApplication>
#include <QDesktopServices>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

/// Puts away a line over the results, with the holder addTopNote() gave it; later, because its
/// own button may be what asked.
void removeTopNote(const tk::ui::NoteBox* note)
{
    QWidget* holder = note != nullptr ? note->parentWidget() : nullptr;
    if (holder != nullptr) {
        holder->hide();
        holder->deleteLater();
    }
}
constexpr int kAskWidth = 440;
} // namespace

void MainWindow::showAbout()
{
    tk::ui::AboutSheet* about = makeAboutSheet(m_dictionaries, nullptr);
    connect(about, &tk::ui::AboutSheet::whatsNewRequested, this, &MainWindow::showWhatsNew);
    connect(about, &tk::ui::AboutSheet::reportRequested, this, &MainWindow::showReport);
    connect(about, &tk::ui::AboutSheet::shortcutsRequested, this, &MainWindow::showShortcuts);
    connect(about, &tk::ui::AboutSheet::allAppsRequested, this, [this] { showMoreApps(u"about"_s); });
    connect(about->findChild<QPushButton*>(u"creditsButton"_s), &QPushButton::clicked, about,
            [this, about] { openSheetOver(makeCreditsSheet(m_dictionaries, nullptr), about); });
    openSheet(about, this);
}

void MainWindow::showDictionaries(bool available)
{
    // Downloads outlive the sheet: they belong to the manager, not to it.
    auto* sheet = new DictionariesSheet(m_manager, m_settings, m_dictionaries, m_roots.constLast());
    sheet->setProStatus(m_pro);
    if (available || m_dictionaries.isEmpty()) {
        sheet->showTab(DictionariesSheet::Available);
    }
    connect(sheet, &DictionariesSheet::whatProAddsRequested, this,
            [this] { showWhatProAdds(services::ProStatus::Source::Dictionary); });
    m_dictionariesSheet = sheet;
    openSheet(sheet, this);
}

void MainWindow::showSettings(int page)
{
    auto* sheet = new SettingsSheet(m_settings, {.dictionaryFolder = services::realPath(m_roots.constLast()),
                                                 .shortcuts = m_shortcuts,
                                                 .tray = m_tray,
                                                 .pro = m_pro});
    sheet->setCurrentPage(page);
    connect(sheet, &SettingsSheet::clearHistoryRequested, this, &MainWindow::clearHistory);
    connect(sheet, &SettingsSheet::undoClearHistoryRequested, this, &MainWindow::undoClearHistory);
    openSheet(sheet, this);
}

void MainWindow::showShortcuts()
{
    auto* sheet = new tk::ui::ShortcutSheet(shortcutGroups());
    sheet->setObjectName(u"shortcutsSheet"_s);
    openSheet(sheet, this);
}

void MainWindow::showWhatsNew()
{
    openSheet(makeWhatsNewSheet(bundledChangelog(), QCoreApplication::applicationVersion(), nullptr), this);
}

void MainWindow::showWhatsNewIfUpdated()
{
    const QString version = QCoreApplication::applicationVersion();
    const bool show = shouldShowWhatsNew(m_settings, version);
    m_settings.setWhatsNewSeenVersion(version);
    if (show) {
        QTimer::singleShot(0, this, &MainWindow::showWhatsNew);
    }
}

void MainWindow::showReport()
{
    openSheet(new ReportSheet(diagnosticsText(m_dictionaries)), this);
}

void MainWindow::showMoreApps(const QString& place)
{
    openSheet(makeMoreAppsSheet(place, nullptr), this);
}

void MainWindow::showAccount()
{
    if (m_pro == nullptr) {
        return;
    }
    auto* sheet = new AccountSheet(*m_pro);
    connect(sheet, &AccountSheet::whatProAddsRequested, this,
            [this] { showWhatProAdds(services::ProStatus::Source::Sheet); });
    openSheet(sheet, this);
}

void MainWindow::showWhatProAdds(services::ProStatus::Source source)
{
    if (m_pro != nullptr) {
        openSheet(new WhatProAddsSheet(*m_pro, source), this);
    }
}

void MainWindow::setProStatus(services::ProStatus* pro)
{
    m_pro = pro;
    if (m_quick != nullptr) {
        m_quick->setProStatus(pro);
    }
    if (pro != nullptr) {
        connect(pro, &services::ProStatus::statusChanged, this, [this] {
            applyProStatus();
            rebuildFilterMenu();
        });
    }
    applyProStatus();
    rebuildFilterMenu();
}

bool MainWindow::isFree() const
{
    const services::ProStatus* pro = m_pro;
    return pro != nullptr && !pro->hasPro();
}

void MainWindow::useOnly(const QString& dictId)
{
    QStringList disabled;
    for (const services::DictionaryInfo& info : std::as_const(m_dictionaries)) {
        if (info.dictId != dictId) {
            disabled << info.dictId;
        }
    }
    m_settings.setDisabledDictionaries(disabled);
}

void MainWindow::switchOn(const QString& dictId)
{
    if (isFree() && !switchedOn().isEmpty()) {
        askForPro(dictId);
        return;
    }
    QStringList disabled = m_settings.disabledDictionaries();
    disabled.removeAll(dictId);
    m_settings.setDisabledDictionaries(disabled);
    if (!m_openAfter.headword.isEmpty()) {
        openVisit(std::exchange(m_openAfter, {}));
    }
}

void MainWindow::askForPro(const QString& dictId)
{
    const QList<const services::DictionaryInfo*> on = switchedOn();
    if (m_pro == nullptr || on.isEmpty()) {
        return;
    }
    auto* prompt = new DictionaryProPrompt(*m_pro, nameOf(on.constFirst()->dictId),
                                           dictId.isEmpty() ? QString() : nameOf(dictId));
    const auto openSaved = [this] {
        if (!m_openAfter.headword.isEmpty()) {
            openVisit(std::exchange(m_openAfter, {}));
        }
    };
    connect(prompt, &DictionaryProPrompt::swapChosen, this, [this, dictId, openSaved] {
        useOnly(dictId);
        openSaved();
    });
    connect(prompt, &DictionaryProPrompt::nowPro, this, [this, dictId, openSaved] {
        // What was asked for: all of them, or this one beside the one that is on.
        QStringList disabled = dictId.isEmpty() ? QStringList() : m_settings.disabledDictionaries();
        disabled.removeAll(dictId);
        m_settings.setDisabledDictionaries(disabled);
        setFilter({});
        openSaved();
    });
    connect(prompt, &DictionaryProPrompt::rejected, this, [this] { m_openAfter = {}; });
    connect(prompt, &DictionaryProPrompt::whatProAddsRequested, this,
            [this] { showWhatProAdds(services::ProStatus::Source::Dictionary); });
    openSheet(prompt, this);
}

void MainWindow::applyProStatus()
{
    if (m_pro == nullptr || !m_libraryOpen) {
        return;
    }
    QString kept;
    if (isFree()) {
        // mocks/pro-prompts.html: the first dictionary in the user's order stays on.
        const QStringList disabled = m_settings.disabledDictionaries();
        const QStringList limited =
            free_limit::disabledForFree(m_dictionaries, m_settings.dictionaryOrder(), disabled);
        if (limited != disabled) {
            m_settings.setDisabledDictionaries(limited);
        }
        if (const auto on = switchedOn();
            !on.isEmpty() && m_dictionaries.size() > free_limit::kDictionaries) {
            kept = nameOf(on.constFirst()->dictId);
        }
    }
    const std::optional<ProNotice> notice = proNotice(*m_pro, kept);
    if (!notice || m_settings.proNotice() == notice->id) {
        return; // each line shows once
    }
    m_settings.setProNotice(notice->id);
    const bool plan = notice->action == ProNotice::Action::ChoosePlan;
    removeTopNote(m_proNote.data()); // the newer line takes the older one's place
    m_proNote = addTopNote(notice->text, plan ? tr("Choose a plan") : tr("What Pro adds"),
                           [this, plan, source = notice->source] {
                               if (m_pro != nullptr && plan) {
                                   QDesktopServices::openUrl(m_pro->checkoutUrl(source));
                               } else {
                                   showWhatProAdds(source);
                               }
                           });
}

tk::ui::NoteBox* MainWindow::addTopNote(const QString& text, const QString& action,
                                        std::function<void()> onAction)
{
    auto* holder = new QWidget;
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(tk::ui::gap::groups(), tk::ui::gap::items(), tk::ui::gap::groups(),
                               tk::ui::gap::items());
    auto* note = new tk::ui::NoteBox(tk::ui::State::Note, text, action, holder);
    note->setObjectName(u"topNote"_s);
    note->setDismissible(true);
    column->addWidget(note);
    m_topNotes->addWidget(holder);
    // The line goes with its holder, later: its own button may be what asked.
    connect(note, &tk::ui::NoteBox::dismissed, holder, &QObject::deleteLater);
    connect(note, &tk::ui::NoteBox::dismissed, holder, &QWidget::hide);
    connect(note, &tk::ui::NoteBox::actionTriggered, this, [holder, act = std::move(onAction)] {
        holder->hide();
        holder->deleteLater();
        act();
    });
    return note;
}

QuickLookup* MainWindow::quickLookup()
{
    if (m_quick == nullptr) {
        // A window of its own, not a child of this one: a child hides with a minimized
        // parent, and the shortcut must work while the main window is minimized.
        m_quick = new QuickLookup(m_lookup, m_settings);
        m_quick->setDictionaries(m_dictionaries);
        m_quick->setProStatus(m_pro);
        connect(m_quick, &QuickLookup::proRequested, this, [this] {
            bringToFront();
            showWhatProAdds(services::ProStatus::Source::QuickLookup);
        });
        connect(m_quick, &QuickLookup::openInMain, this, [this](const QString& word) {
            // Shown before the popup closes: closing the only visible window quits the app.
            bringToFront();
            m_quick->close();
            // The entry is what was asked for; a sheet may give way to the one it was opened over.
            while (tk::ui::Sheet* sheet = openedSheet(this)) {
                sheet->finish(false);
            }
            if (!word.isEmpty()) {
                setQuery(word);
            }
        });
    }
    return m_quick;
}

void MainWindow::showQuickLookup(const QString& word, const QByteArray& activationToken, bool pickSelection)
{
    quickLookup()->present(word, activationToken, pickSelection);
}

void MainWindow::setGlobalShortcuts(services::GlobalShortcuts* shortcuts)
{
    if (m_shortcuts != nullptr) {
        disconnect(m_shortcuts, nullptr, this, nullptr);
    }
    m_shortcuts = shortcuts;
    if (shortcuts != nullptr) {
        connect(shortcuts, &services::GlobalShortcuts::stateChanged, this,
                &MainWindow::onShortcutStateChanged);
        onShortcutStateChanged();
    }
}

void MainWindow::onShortcutStateChanged()
{
    using State = services::GlobalShortcuts::State;
    const services::GlobalShortcuts* const shortcuts = m_shortcuts;
    if (shortcuts == nullptr) {
        return;
    }
    // A recorded key is "none" only when the user turned it off (mocks/windows.html note 2).
    if (shortcuts->state() != State::NoKey || shortcuts->recordsKey()) {
        removeTopNote(m_noKeyNotice.data()); // a key arrived (mocks/quick-lookup-no-key.html)
        m_noKeyNotice = nullptr;
        return;
    }
    if (m_noKeyNotice != nullptr || m_settings.quickLookupNoKeyNoticeShown()) {
        return;
    }
    m_settings.setQuickLookupNoKeyNoticeShown(true);
    m_noKeyNotice = addTopNote(
        tr("Quick lookup has no key yet: the desktop did not assign one."), tr("Choose a key..."), [this] {
            if (quick_lookup_key::canChange(m_shortcuts)) {
                quick_lookup_key::openSettings(m_shortcuts);
            } else {
                showSettings(SettingsSheet::QuickLookup); // where to choose one, in words
            }
        });
}

void MainWindow::quit()
{
    if (activeDownloads() > 0) {
        askToQuit();
        return;
    }
    quitNow();
}

void MainWindow::quitNow()
{
    // QApplication::quit() closes every window first and gives up if one refuses.
    m_quitting = true;
    QApplication::quit();
}

void MainWindow::askToQuit()
{
    QList<services::DownloadStatus> active;
    for (const services::DownloadStatus& status : m_manager.downloads()) {
        if (status.state != services::DownloadStatus::Failed) {
            active << status;
        }
    }
    if (active.isEmpty()) {
        quitNow();
        return;
    }
    if (!isVisible() || isMinimized()) {
        bringToFront(); // asked from the tray
    }
    const services::DownloadStatus& first = active.constFirst();
    QString where = tr("%1 is at %2.").arg(nameOf(first.dictId), amountText(first.received, first.total));
    if (active.size() > 1) {
        where = tr("%1 dictionaries are still downloading.").arg(active.size());
    } else if (first.state == services::DownloadStatus::Installing) {
        where = tr("%1 is being installed.").arg(nameOf(first.dictId));
    }
    auto* sheet = new tk::ui::Sheet(tr("Quit while a dictionary downloads?"));
    sheet->setObjectName(u"quitSheet"_s);
    sheet->setWidthPx(kAskWidth);
    sheet->body()->addWidget(new tk::ui::Paragraph(
        where + u' ' + tr("What has come is kept, and the download can carry on next time."), sheet));
    const tk::ui::FootButtons foot = sheet->setFoot(tr("Quit"));
    foot.cancel->setText(tr("Keep downloading"));
    connect(foot.primary, &QPushButton::clicked, this, &MainWindow::quitNow);
    openSheet(sheet, this);
    foot.cancel->setFocus();
}

} // namespace omnidict::ui
