#include "ui/main_bar.h"

#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/shortcut_list.h"
#include "ui/theme.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
constexpr int kBarHeight = 52;
constexpr int kRingFrameMs = 40;
constexpr int kSideMargin = 16;
constexpr int kSearchWidth = 380;
constexpr int kLeastSearch = 90;
constexpr int kFilterWidth = 190;
constexpr int kLeastFilter = 96;
constexpr int kNameWidth = 1100;  ///< narrower, the app's name leaves its mark alone
constexpr int kNarrowWidth = 720; ///< narrower, the filter gives its icon for the name
} // namespace

MainBar::MainBar(QWidget* parent)
    : QWidget(parent)
    , m_brand(tk::ui::brandMark(u"Omnidict"_s, appPicture(), this))
    , m_brandName(m_brand->findChild<QLabel*>())
    , m_find(new QWidget(this))
    , m_search(tk::ui::searchField(tr("Search"), {}, m_find))
    , m_filter(tk::ui::button({}, tk::ui::Kind::Default, tk::ui::Size::Default, u"library"_s, m_find))
    , m_filterMenu(new QMenu(this))
    , m_end(new QWidget(this))
    , m_dictionaries(tk::ui::iconButton(u"library"_s, tr("Dictionaries"), {}, tk::ui::Kind::Flat,
                                        tk::ui::Size::Default, m_end))
    , m_ring(new QTimer(this))
    , m_menu(tk::ui::iconButton(u"menu"_s, tr("Main menu"), {}, tk::ui::Kind::Flat, tk::ui::Size::Default,
                                m_end))
    , m_mainMenu(new QMenu(this))
{
    m_search->setObjectName(u"search"_s);
    m_filter->setObjectName(u"dictionaryFilter"_s);
    tk::ui::setOpensMenu(m_filter);
    m_dictionaries->setObjectName(u"dictionariesButton"_s);
    m_menu->setObjectName(u"menuButton"_s);
    m_menu->setToolTip(tk::ui::tipWithKey(tr("Main menu"), shortcutSequences(u"menu"_s).value(0)));
    connect(m_filter, &QPushButton::clicked, this, &MainBar::openFilterMenu);
    connect(m_menu, &QToolButton::clicked, this, &MainBar::openMainMenu);
    connect(m_dictionaries, &QToolButton::clicked, this, &MainBar::dictionariesRequested);

    m_ring->setInterval(kRingFrameMs);
    connect(m_ring, &QTimer::timeout, m_dictionaries, qOverload<>(&QWidget::update));

    auto* find = new QHBoxLayout(m_find);
    find->setContentsMargins(0, 0, 0, 0);
    find->setSpacing(tk::ui::gap::related());
    find->addWidget(m_search, 1);
    find->addWidget(m_filter);
    auto* end = new QHBoxLayout(m_end);
    end->setContentsMargins(0, 0, 0, 0);
    end->setSpacing(tk::ui::gap::related());
    end->addWidget(m_dictionaries);
    end->addWidget(m_menu);

    // The sides share what the search leaves, so it stands in the middle of the window.
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::scaled(kSideMargin), 0, tk::ui::scaled(kSideMargin), 0);
    row->setSpacing(tk::ui::gap::related());
    auto* start = new QHBoxLayout;
    start->addWidget(m_brand);
    start->addStretch(1);
    auto* finish = new QHBoxLayout;
    finish->addStretch(1);
    finish->addWidget(m_end);
    row->addLayout(start, 1);
    row->addWidget(m_find);
    row->addLayout(finish, 1);
    setFilterName(tr("All dictionaries"));
    setDownloads(0);
    const auto rescale = [this] {
        setFixedHeight(tk::ui::scaled(kBarHeight));
        fit();
    };
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, rescale);
    rescale();
}

MainBar::~MainBar() = default;

void MainBar::setFilterName(const QString& name)
{
    m_filterName = name;
    const QString words = tr("Search in: %1").arg(name);
    m_filter->setToolTip(tk::ui::tipWithKey(words, shortcutSequences(u"filter"_s).value(0)));
    m_filter->setAccessibleName(words);
    fit();
}

void MainBar::setDownloads(int count)
{
    QString name = tr("Dictionaries");
    if (count > 0) {
        name = count == 1 ? tr("Dictionaries: 1 download in progress")
                          : tr("Dictionaries: %1 downloads in progress").arg(count);
    }
    m_dictionaries->setToolTip(tk::ui::tipWithKey(name, shortcutSequences(u"dictionaries"_s).value(0)));
    m_dictionaries->setAccessibleName(name);
    // The module's busy look, but the button still opens the sheet with the downloads.
    m_dictionaries->setProperty("busy", count > 0);
    m_dictionaries->update();
    if (count == 0) {
        m_ring->stop();
    } else if (!m_ring->isActive()) {
        m_ring->start();
    }
}

void MainBar::setSearchable(bool searchable)
{
    m_search->setEnabled(searchable);
    m_filter->setEnabled(searchable);
}

void MainBar::openFilterMenu()
{
    if (m_filter->isEnabled()) {
        tk::ui::popUnder(m_filterMenu, m_filter);
    }
}

void MainBar::openMainMenu()
{
    tk::ui::popUnder(m_mainMenu, m_menu);
}

void MainBar::nameFilter(int room)
{
    // The button's own chrome (icon, arrow, padding), then the name in what is left.
    m_filter->setText(m_filterName);
    m_filter->ensurePolished();
    const int wanted = m_filter->sizeHint().width();
    const int width = std::clamp(wanted, tk::ui::scaled(kLeastFilter), room);
    const int words = m_filter->fontMetrics().horizontalAdvance(m_filterName);
    if (wanted > width) {
        m_filter->setText(m_filter->fontMetrics().elidedText(m_filterName, Qt::ElideRight,
                                                             std::max(0, words - (wanted - width))));
    }
    m_filter->setFixedWidth(width);
}

void MainBar::fit()
{
    if (layout() == nullptr) {
        return;
    }
    m_brandName->setVisible(width() >= tk::ui::scaled(kNameWidth));
    m_filter->setProperty("glyph", width() < tk::ui::scaled(kNarrowWidth) ? QString() : u"library"_s);
    const int gap = tk::ui::gap::related();
    const int room = width() - (2 * tk::ui::scaled(kSideMargin)) - m_brand->sizeHint().width() -
                     m_end->sizeHint().width() - (2 * gap);
    const int filterRoom = std::clamp(room - gap - tk::ui::scaled(kLeastSearch), tk::ui::scaled(kLeastFilter),
                                      tk::ui::scaled(kFilterWidth));
    nameFilter(filterRoom);
    const int wanted = tk::ui::scaled(kSearchWidth) + gap + m_filter->width();
    const int least = tk::ui::scaled(kLeastSearch) + gap + m_filter->width();
    m_find->setFixedWidth(std::max(least, std::min(wanted, room)));
}

QSize MainBar::minimumSizeHint() const
{
    const int sides = m_brand->sizeHint().width() - (m_brandName->isHidden() ? 0 : m_brandName->width()) +
                      m_end->sizeHint().width();
    return {sides + tk::ui::scaled(kLeastSearch + kLeastFilter + (2 * kSideMargin)) +
                (3 * tk::ui::gap::related()),
            tk::ui::scaled(kBarHeight)};
}

void MainBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fit();
}

void MainBar::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.fillRect(rect(), tk::ui::tokens().bar);
}

} // namespace omnidict::ui
