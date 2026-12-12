#include "ui/entry_pane.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/entry_view.h"
#include "ui/shortcut_list.h"
#include "ui/state_pane.h"
#include "ui/theme.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

QToolButton* barButton(const QString& icon, const QString& name, QWidget* parent)
{
    QToolButton* button =
        tk::ui::iconButton(icon, name, {}, tk::ui::Kind::Flat, tk::ui::Size::Default, parent);
    button->setObjectName(name);
    return button;
}

void nameButton(QToolButton* button, const QString& name, const QKeySequence& key)
{
    button->setToolTip(tk::ui::tipWithKey(name, key));
    button->setAccessibleName(name);
}

} // namespace

EntryPane::EntryPane(QWidget* parent)
    : Pane(parent, Qt::LeftEdge, /*panelColour=*/false)
    , m_bar(buildBar())
    , m_stack(new QStackedWidget(this))
    , m_entry(new EntryView(m_stack))
    , m_message(new StatePane(m_stack))
{
    m_entry->setObjectName(u"entry"_s);
    m_message->setObjectName(u"entryMessage"_s);
    m_stack->addWidget(m_entry);
    m_stack->addWidget(m_message);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(1, 0, 0, 0); // the hairline
    column->setSpacing(0);
    column->addWidget(m_bar);
    column->addWidget(m_stack, 1);
    m_stack->setCurrentWidget(m_message);
    m_bar->hide();
    setNavigation(false, false, false);
    refreshStar();
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, &EntryPane::refreshStar);
}

EntryPane::~EntryPane() = default;

void EntryPane::paintEvent(QPaintEvent* event)
{
    QPainter(this).fillRect(rect(), entryShade());
    Pane::paintEvent(event); // the hairline
}

QWidget* EntryPane::buildBar()
{
    auto* bar = new QWidget(this);
    auto* column = new QVBoxLayout(bar);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto* row = new QHBoxLayout;
    row->setContentsMargins(tk::ui::gap::groups(), tk::ui::gap::related(), tk::ui::gap::groups(),
                            tk::ui::gap::related());
    row->setSpacing(tk::ui::gap::small());
    m_back = barButton(u"arrow-left"_s, u"backButton"_s, bar);
    m_forward = barButton(u"arrow-right"_s, u"forwardButton"_s, bar);
    m_source = new tk::ui::ElidedLabel({}, bar);
    m_source->setObjectName(u"entrySource"_s);
    tk::ui::setRole(m_source, tk::ui::Role::Small);
    tk::ui::setTone(m_source, tk::ui::Tone::Muted);
    m_copy = barButton(u"copy"_s, u"copyButton"_s, bar);
    nameButton(m_copy, tr("Copy entry"), shortcutSequences(u"copy"_s).value(0));
    m_star = barButton(u"star"_s, u"favoriteButton"_s, bar);
    row->addWidget(m_back);
    row->addWidget(m_forward);
    row->addSpacing(tk::ui::gap::small());
    row->addWidget(m_source, 1);
    row->addSpacing(tk::ui::gap::small());
    row->addWidget(m_copy);
    row->addWidget(m_star);
    column->addLayout(row);
    column->addWidget(tk::ui::hairline(bar));
    connect(m_back, &QToolButton::clicked, this, &EntryPane::backRequested);
    connect(m_forward, &QToolButton::clicked, this, &EntryPane::forwardRequested);
    connect(m_copy, &QToolButton::clicked, this, &EntryPane::copyRequested);
    connect(m_star, &QToolButton::clicked, this, [this] {
        setFavourite(!m_favourite);
        Q_EMIT favouriteToggled(m_favourite);
    });
    return bar;
}

void EntryPane::showEntry(const QString& html, const QString& credit, const QString& source, bool favourite)
{
    m_entry->showEntry(html, credit);
    m_source->setText(source);
    m_copy->show();
    m_star->show();
    setFavourite(favourite);
    showBar(true);
    m_stack->setCurrentWidget(m_entry);
}

tk::ui::EmptyState* EntryPane::showMessage(const QString& icon, const QString& title, const QString& text,
                                           bool withBar)
{
    m_source->setText({});
    m_copy->hide(); // nothing to copy or star
    m_star->hide();
    showBar(withBar);
    tk::ui::EmptyState* message = m_message->showMessage(icon, title, text);
    m_stack->setCurrentWidget(m_message);
    return message;
}

void EntryPane::showLoading(const QString& words)
{
    m_source->setText({});
    m_copy->hide();
    m_star->hide();
    showBar(false);
    m_message->showLoading(words);
    m_stack->setCurrentWidget(m_message);
}

bool EntryPane::showsEntry() const
{
    return m_stack->currentWidget() == m_entry;
}

void EntryPane::setFavourite(bool favourite)
{
    m_favourite = favourite;
    refreshStar();
}

void EntryPane::setNavigation(bool back, bool forward, bool toList)
{
    const QList<QKeySequence> keys = shortcutSequences(u"history"_s);
    nameButton(m_back, toList ? tr("Back to the results") : tr("Back"), keys.value(0));
    nameButton(m_forward, tr("Forward"), keys.value(1));
    m_back->setEnabled(back);
    m_forward->setEnabled(forward);
}

void EntryPane::setAlone(bool alone)
{
    m_alone = alone;
    showBar(m_barWanted);
}

void EntryPane::showBar(bool wanted)
{
    m_barWanted = wanted;
    m_bar->setVisible(wanted || m_alone);
}

void EntryPane::refreshStar()
{
    // Two glyphs that carry the star's own colour: the module's buttons draw every icon in the
    // colour of their words.
    const QString filled = tk::ui::isDark() ? u"favourite-dark"_s : u"favourite-light"_s;
    m_star->setProperty("glyph", m_favourite ? filled : u"star"_s);
    nameButton(m_star, m_favourite ? tr("Remove from favourites") : tr("Add to favourites"),
               shortcutSequences(u"favourite"_s).value(0));
    m_star->update();
}

} // namespace omnidict::ui
