#include "ui/installed_page.h"

#include "core/settings.h"
#include "services/real_path.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/download_pace.h"
#include "ui/free_limit.h"
#include "ui/scroll_body.h"
#include "ui/sheets.h"
#include "ui/state_pane.h"

#include <QAction>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr const char* kDictId = "dictId";
constexpr int kNarrowPage = 600; ///< below it the new version goes from the row

bool isUnderRoot(const QString& path, const QString& root)
{
    if (root.isEmpty() || path.isEmpty()) {
        return false;
    }
    const QString absPath = QFileInfo(path).absoluteFilePath();
    return absPath.startsWith(QDir(root).absolutePath() + u'/');
}

std::optional<services::DownloadStatus> downloadOf(const services::DictionaryManager& manager,
                                                   const QString& dictId)
{
    const QList<services::DownloadStatus> downloads = manager.downloads();
    const auto it = std::ranges::find_if(
        downloads, [&](const services::DownloadStatus& status) { return status.dictId == dictId; });
    return it != downloads.end() ? std::optional(*it) : std::nullopt;
}

template <typename T>
T* part(const QWidget* row, const QString& name, const QString& dictId)
{
    return row->findChild<T*>(name + u'_' + dictId);
}

} // namespace

const core::CatalogEntry* newerVersion(const core::Catalog& catalog, const services::DictionaryInfo& info)
{
    for (const core::CatalogEntry& entry : catalog.dictionaries) {
        if (entry.dictId == info.dictId && core::compareVersions(entry.version, info.version) > 0) {
            return &entry;
        }
    }
    return nullptr;
}

InstalledPage::InstalledPage(services::DictionaryManager& manager, core::Settings& settings,
                             QString dictionariesRoot, QWidget* parent)
    : QWidget(parent)
    , m_manager(manager)
    , m_settings(settings)
    , m_root(std::move(dictionariesRoot))
    , m_pace(new DownloadPace(manager, this))
    , m_stack(new QStackedWidget(this))
    , m_scroll(new QScrollArea(m_stack))
    , m_rows(tk::ui::listColumn())
    , m_empty(new StatePane(m_stack))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack);

    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new ScrollBody(m_scroll);
    auto* column = new QVBoxLayout(content);
    // Rows have room of their own at the sides: their words line up with the sheet's.
    const int side = tk::ui::pad::sheet() - tk::ui::pad::row();
    column->setContentsMargins(side, 0, side, tk::ui::gap::groups());
    column->setSpacing(tk::ui::gap::items());
    column->addLayout(m_rows);
    auto* words = new QVBoxLayout;
    words->setContentsMargins(tk::ui::pad::row(), 0, tk::ui::pad::row(), 0);
    words->setSpacing(tk::ui::gap::items());
    m_orderHint = new tk::ui::StatusLine(tk::ui::State::Note,
                                         tr("Drag to change the order: results appear in the same order. A "
                                            "dictionary that is switched off stays on this computer."),
                                         {}, content);
    m_orderHint->setObjectName(u"orderHint"_s);
    words->addWidget(m_orderHint);
    m_use = tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, content);
    m_use->setObjectName(u"installedFooter"_s);
    words->addWidget(m_use);
    column->addLayout(words);
    column->addStretch(1);
    m_scroll->setWidget(content);
    m_scroll->setObjectName(u"installedList"_s);
    m_stack->addWidget(m_scroll);
    m_empty->setObjectName(u"installedEmpty"_s);
    m_stack->addWidget(m_empty);

    connect(&m_manager, &services::DictionaryManager::downloadChanged, this,
            [this](const services::DownloadStatus& status) { refreshRow(status.dictId); });
    connect(&m_manager, &services::DictionaryManager::downloadsChanged, this, [this] {
        for (const QString& dictId : m_rowOf.keys()) {
            refreshRow(dictId);
        }
    });
    connect(&m_settings, &core::Settings::dictionaryPreferencesChanged, this,
            &InstalledPage::refreshSwitches);
}

InstalledPage::~InstalledPage() = default;

void InstalledPage::setInstalled(const QList<services::DictionaryInfo>& installed)
{
    m_installed = installed;
    rebuild();
}

void InstalledPage::refresh()
{
    rebuild();
}

int InstalledPage::updateCount() const
{
    return static_cast<int>(std::ranges::count_if(m_installed, [this](const services::DictionaryInfo& info) {
        return newerVersion(m_manager.catalog(), info) != nullptr;
    }));
}

const services::DictionaryInfo* InstalledPage::find(const QString& dictId) const
{
    const auto it = std::ranges::find_if(
        m_installed, [&](const services::DictionaryInfo& info) { return info.dictId == dictId; });
    return it != m_installed.end() ? &*it : nullptr;
}

QStringList InstalledPage::orderedIds() const
{
    QStringList result;
    for (const QString& dictId : m_settings.dictionaryOrder()) {
        if (find(dictId) != nullptr && !result.contains(dictId)) {
            result << dictId;
        }
    }
    QList<const services::DictionaryInfo*> rest;
    for (const services::DictionaryInfo& info : m_installed) {
        if (!result.contains(info.dictId)) {
            rest << &info;
        }
    }
    std::ranges::sort(rest,
                      [](const auto* a, const auto* b) { return a->name.localeAwareCompare(b->name) < 0; });
    for (const services::DictionaryInfo* info : std::as_const(rest)) {
        result << info->dictId;
    }
    return result;
}

void InstalledPage::rebuild()
{
    // The focus comes back to the same control of the same row.
    const QWidget* focused = focusWidget();
    const QString focusName = focused != nullptr && isAncestorOf(focused) ? focused->objectName() : QString();
    while (const QLayoutItem* item = m_rows->takeAt(0)) {
        item->widget()->hide();
        item->widget()->deleteLater(); // later: a switch of the row may be what asked for this
        delete item;
    }
    m_rowOf.clear();
    const bool several = m_installed.size() > 1;
    for (const QString& dictId : orderedIds()) {
        m_rows->addWidget(buildRow(*find(dictId), several));
        refreshRow(dictId);
    }
    if (!focusName.isEmpty()) {
        for (const tk::ui::ListRow* row : std::as_const(m_rowOf)) {
            if (auto* same = row->findChild<QWidget*>(focusName); same != nullptr) {
                same->setFocus();
            }
        }
    }
    m_orderHint->setVisible(several);
    refreshSwitches();
    refreshWords();
}

void InstalledPage::refreshWords()
{
    if (m_installed.isEmpty()) {
        const qsizetype offered = m_manager.catalog().dictionaries.size();
        const QString offer = offered > 1
                                  ? tr("Choose from %1 free dictionaries.").arg(QLocale().toString(offered))
                                  : tr("Choose from free dictionaries in many languages.");
        tk::ui::EmptyState* empty = m_empty->showMessage(
            u"library"_s, tr("No dictionaries yet"),
            offer + u' ' + tr("Once downloaded, they work without an internet connection."));
        QPushButton* browse = tk::ui::button(tr("Browse dictionaries"), tk::ui::Kind::Primary,
                                             tk::ui::Size::Default, u"library"_s, empty);
        browse->setObjectName(u"browseDictionaries"_s);
        connect(browse, &QPushButton::clicked, this, &InstalledPage::browseRequested);
        empty->addAction(browse);
        m_stack->setCurrentWidget(m_empty);
        return;
    }
    m_stack->setCurrentWidget(m_scroll);
    qint64 total = 0;
    for (const services::DictionaryInfo& info : std::as_const(m_installed)) {
        total += QFileInfo(info.path).size();
    }
    m_use->setText(m_installed.size() == 1
                       ? tr("1 dictionary uses %1").arg(sizeText(total))
                       : tr("%1 dictionaries use %2").arg(m_installed.size()).arg(sizeText(total)));
}

QWidget* InstalledPage::buildRow(const services::DictionaryInfo& info, bool several)
{
    const QString name = shortName(info.name);
    auto* row = new tk::ui::ListRow(name);
    row->setMinimumHeight(0); // the height of its two lines, not the one-line least of ListRow
    row->setObjectName(u"installedRow_"_s + info.dictId);
    row->setProperty(kDictId, info.dictId);
    row->setGrip(several);
    if (several) {
        row->gripHandle()->setAccessibleName(tr("Drag to reorder"));
        row->gripHandle()->installEventFilter(this);
    }
    m_rowOf.insert(info.dictId, row);

    const auto add = [row](QWidget* control, const QString& objectName) {
        control->setObjectName(objectName);
        row->addAction(control);
    };
    const auto install = [this, dictId = info.dictId] {
        const services::DictionaryInfo* installed = find(dictId);
        const core::CatalogEntry* newer =
            installed != nullptr ? newerVersion(m_manager.catalog(), *installed) : nullptr;
        if (newer != nullptr) {
            m_manager.install(core::CatalogEntry(*newer));
        }
    };
    QPushButton* update =
        tk::ui::button(tr("Update"), tk::ui::Kind::Default, tk::ui::Size::Small, u"download"_s, row);
    connect(update, &QPushButton::clicked, this, install);
    add(update, u"installedUpdateButton_"_s + info.dictId);
    QPushButton* again = tk::ui::button(tr("Try again"), tk::ui::Kind::Default, tk::ui::Size::Small, {}, row);
    again->setToolTip(tr("Update %1 again").arg(name));
    connect(again, &QPushButton::clicked, this, install);
    add(again, u"installedRetryButton_"_s + info.dictId);
    QToolButton* cancel =
        tk::ui::iconButton(u"x"_s, tr("Cancel the update"), {}, tk::ui::Kind::Flat, tk::ui::Size::Small, row);
    connect(cancel, &QToolButton::clicked, this, [this, dictId = info.dictId] { m_manager.cancel(dictId); });
    add(cancel, u"installedCancelButton_"_s + info.dictId);

    auto* toggle = new tk::ui::Switch({}, {}, row);
    toggle->setAccessibleName(tr("Show %1 in search").arg(name));
    toggle->setToolTip(toggle->accessibleName());
    toggle->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    toggle->setFixedWidth(toggle->sizeHint().width()); // no words: no room kept for them
    connect(toggle, &tk::ui::Switch::toggled, this,
            [this, dictId = info.dictId](bool on) { switchOne(dictId, on); });
    add(toggle, u"dictSwitch_"_s + info.dictId);
    addRowMenu(row, info, several);
    return row;
}

void InstalledPage::addRowMenu(tk::ui::ListRow* row, const services::DictionaryInfo& info, bool several)
{
    const bool removable = isUnderRoot(info.path, m_root);
    QStringList what;
    if (several) {
        what << tr("move up") << tr("move down");
    }
    what << tr("show in folder");
    if (removable) {
        what << tr("remove");
    }
    QToolButton* more = tk::ui::iconButton(u"ellipsis"_s, tr("More: %1").arg(what.join(u", "_s)), {},
                                           tk::ui::Kind::Flat, tk::ui::Size::Small, row);
    more->setObjectName(u"moreButton_"_s + info.dictId);
    more->setAccessibleName(tr("More"));
    auto* menu = new QMenu(more);
    menu->setObjectName(u"moreMenu_"_s + info.dictId);
    if (several) {
        const auto addMove = [&](const QString& icon, const QString& text, Qt::Key key, int direction) {
            QAction* action = tk::ui::addMenuItem(menu, icon, text, QKeySequence(Qt::ALT | key));
            // With the focus anywhere in the row, too.
            action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            row->QWidget::addAction(action);
            connect(action, &QAction::triggered, this,
                    [this, dictId = info.dictId, direction] { move(dictId, direction); });
            return action;
        };
        QAction* up = addMove(u"arrow-up"_s, tr("Move up"), Qt::Key_Up, -1);
        QAction* down = addMove(u"arrow-down"_s, tr("Move down"), Qt::Key_Down, 1);
        connect(menu, &QMenu::aboutToShow, this, [this, row, up, down] {
            const int at = m_rows->indexOf(row);
            up->setEnabled(at > 0);
            down->setEnabled(at < m_rows->count() - 1);
        });
        connect(
            menu, &QMenu::aboutToHide, this,
            [up, down] {
                up->setEnabled(true); // the keys keep working in the row; move() knows the ends
                down->setEnabled(true);
            },
            Qt::QueuedConnection);
    }
    const QAction* folder = tk::ui::addMenuItem(menu, u"folder-open"_s, tr("Show in folder"));
    connect(folder, &QAction::triggered, this, [path = info.path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(services::realPath(path)).absolutePath()));
    });
    if (removable) {
        menu->addSeparator();
        QAction* remove = tk::ui::addDangerItem(menu, u"trash"_s, tr("Remove..."));
        remove->setObjectName(u"removeAction_"_s + info.dictId);
        connect(remove, &QAction::triggered, this,
                [this, dictId = info.dictId] { Q_EMIT removeAsked(dictId); });
    }
    connect(more, &QToolButton::clicked, this, [menu, more] { tk::ui::popUnder(menu, more); });
    row->addAction(more);
}

void InstalledPage::refreshRow(const QString& dictId)
{
    tk::ui::ListRow* row = m_rowOf.value(dictId);
    const services::DictionaryInfo* info = find(dictId);
    if (row == nullptr || info == nullptr) {
        return;
    }
    using Status = services::DownloadStatus;
    const std::optional<Status> status = downloadOf(m_manager, dictId);
    const bool failed = status && status->state == Status::Failed;
    const bool running = status && !failed;
    const core::CatalogEntry* newer = newerVersion(m_manager.catalog(), *info);
    const bool offered = newer != nullptr && !status;

    if (failed) {
        row->setNote(tr("The update stopped: %1 The installed version keeps working.").arg(status->error),
                     tk::ui::State::Error, true);
    } else {
        row->setNote(tr("%1, %2 entries, %3 on disk")
                         .arg(providerOf(info->name, info->publisher), QLocale().toString(info->entryCount),
                              sizeText(QFileInfo(info->path).size())));
    }
    QString busy;
    if (running && status->state == Status::Waiting) {
        busy = tr("Waiting to update...");
    } else if (running && status->state == Status::Installing) {
        busy = tr("Installing the update...");
    } else if (running) {
        busy = tr("Updating, %1").arg(m_pace->words(*status, true));
    }
    row->setBusy(busy);
    row->setBadge(offered && !m_narrow ? tr("Update %1").arg(newer->version) : QString(),
                  tk::ui::BadgeKind::Accent);
    auto* update = part<QPushButton>(row, u"installedUpdateButton"_s, dictId);
    update->setVisible(offered);
    if (offered) {
        update->setToolTip(tr("Update to version %1").arg(newer->version));
    }
    part<QPushButton>(row, u"installedRetryButton"_s, dictId)->setVisible(failed);
    part<QToolButton>(row, u"installedCancelButton"_s, dictId)
        ->setVisible(running && status->state != Status::Installing);
}

void InstalledPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const bool narrow = width() < tk::ui::scaled(kNarrowPage);
    if (narrow != m_narrow) {
        m_narrow = narrow;
        for (const QString& dictId : m_rowOf.keys()) {
            refreshRow(dictId);
        }
    }
}

void InstalledPage::refreshSwitches()
{
    const QStringList disabled = m_settings.disabledDictionaries();
    for (auto it = m_rowOf.cbegin(); it != m_rowOf.cend(); ++it) {
        const bool on = !disabled.contains(it.key());
        auto* toggle = part<tk::ui::Switch>(it.value(), u"dictSwitch"_s, it.key());
        if (toggle->isChecked() != on) {
            const QSignalBlocker blocker(toggle);
            toggle->setChecked(on);
        }
        tk::ui::setTone(it.value()->titleLabel(), on ? tk::ui::Tone::Text : tk::ui::Tone::Muted);
    }
}

void InstalledPage::switchOne(const QString& dictId, bool on)
{
    QStringList disabled = m_settings.disabledDictionaries();
    if (on && m_pro != nullptr && !m_pro->hasPro()) {
        QStringList others = free_limit::switchedOn(m_installed, m_settings.dictionaryOrder(), disabled);
        others.removeAll(dictId);
        if (others.size() >= free_limit::kDictionaries) {
            refreshSwitches(); // stays off until the question is answered
            Q_EMIT proAsked(dictId);
            return;
        }
    }
    disabled.removeAll(dictId);
    if (!on) {
        disabled.append(dictId);
    }
    m_settings.setDisabledDictionaries(disabled);
    refreshSwitches();
}

void InstalledPage::move(const QString& dictId, int direction)
{
    tk::ui::ListRow* row = m_rowOf.value(dictId);
    const int from = m_rows->indexOf(row);
    const int to = from + direction;
    if (from < 0 || to < 0 || to >= m_rows->count()) {
        return;
    }
    m_rows->removeWidget(row);
    m_rows->insertWidget(to, row);
    m_rows->activate();
    m_scroll->ensureWidgetVisible(row, 0, 0);
    writeOrder();
}

void InstalledPage::dragTo(tk::ui::ListRow* row, int y)
{
    const int at = m_rows->indexOf(row);
    for (int i = 0; i < m_rows->count(); ++i) {
        const QWidget* other = m_rows->itemAt(i)->widget();
        const int middle = other->geometry().center().y();
        if ((i < at && y < middle) || (i > at && y > middle)) {
            m_rows->removeWidget(row);
            m_rows->insertWidget(i, row);
            m_rows->activate();
            m_scroll->ensureWidgetVisible(row, 0, 0);
            return;
        }
    }
}

bool InstalledPage::eventFilter(QObject* watched, QEvent* event)
{
    // Dragging a row by its handle: the row moves as the pointer passes its neighbours.
    auto* handle = qobject_cast<QWidget*>(watched);
    auto* row = handle != nullptr ? qobject_cast<tk::ui::ListRow*>(handle->parentWidget()) : nullptr;
    if (row == nullptr) {
        return QWidget::eventFilter(watched, event);
    }
    const auto type = event->type();
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease) {
        const bool press = type == QEvent::MouseButtonPress;
        row->setSelected(press);
        if (!press) {
            writeOrder();
        }
        return true;
    }
    if (type == QEvent::MouseMove && row->isSelected()) {
        const auto* moved = static_cast<QMouseEvent*>(event);
        dragTo(row, row->parentWidget()->mapFromGlobal(moved->globalPosition()).toPoint().y());
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void InstalledPage::writeOrder()
{
    QStringList order;
    for (int i = 0; i < m_rows->count(); ++i) {
        order << m_rows->itemAt(i)->widget()->property(kDictId).toString();
    }
    if (order != orderedIds()) {
        m_settings.setDictionaryOrder(order);
    }
}

} // namespace omnidict::ui
