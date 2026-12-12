#include "ui/what_pro_adds_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QDesktopServices>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kWidth = 540;
constexpr int kMarkColumn = 56;

struct Row
{
    QString name;
    QString detail;
    QString free; ///< empty: included; "-": not included; else the words
    QString pro;
};

/// What Free or Pro has: a tick, a dash, or a word ("1", "All").
QWidget* mark(const QString& text, QWidget* parent)
{
    const bool missing = text == u"-"_s;
    QWidget* widget = nullptr;
    if (text.isEmpty() || missing) {
        widget = new tk::ui::Icon(missing ? u"minus"_s : u"check"_s,
                                  missing ? tk::ui::Tone::Muted : tk::ui::Tone::Success, tk::ui::size::icon(),
                                  parent);
        widget->setToolTip(missing ? QObject::tr("Not included") : QObject::tr("Included"));
        widget->setAccessibleName(widget->toolTip());
    } else {
        widget = tk::ui::label(text, tk::ui::Role::Body, tk::ui::Tone::Text, parent);
    }
    return widget;
}

QWidget* nameCell(const Row& row, QWidget* parent)
{
    auto* cell = new QWidget(parent);
    auto* lines = new QVBoxLayout(cell);
    lines->setContentsMargins(0, tk::ui::gap::related(), 0, tk::ui::gap::related());
    lines->setSpacing(0);
    lines->addWidget(tk::ui::label(row.name, tk::ui::Role::Body, tk::ui::Tone::Text, cell));
    QLabel* detail = tk::ui::label(row.detail, tk::ui::Role::Small, tk::ui::Tone::Muted, cell);
    detail->setWordWrap(true);
    lines->addWidget(detail);
    return cell;
}

} // namespace

WhatProAddsSheet::WhatProAddsSheet(services::ProStatus& pro, services::ProStatus::Source source,
                                   QWidget* parent)
    : Sheet(tr("What Pro adds"), parent, tk::ui::SheetWidth::Medium)
{
    setObjectName(u"whatProAddsSheet"_s);
    setWidthPx(kWidth);
    QLabel* lead =
        tk::ui::label(tr("Looking words up is free for good, with every dictionary to choose from, "
                         "one at a time. Pro searches all of them at once and adds quick lookup."),
                      tk::ui::Role::Body, tk::ui::Tone::Muted, this);
    lead->setWordWrap(true);
    body()->addWidget(lead);
    body()->addWidget(buildTable());
    if (pro.tier() == services::ProStatus::Tier::Pro) {
        setCloseFoot(); // bought already: nothing to choose
        return;
    }
    const tk::ui::FootButtons foot = setFoot(tr("Choose a plan"));
    foot.cancel->setText(tr("Close"));
    foot.primary->setObjectName(u"whatProChoose"_s);
    foot.primary->setProperty("glyph", u"external-link"_s);
    foot.primary->setToolTip(tr("Opens the checkout in your browser, with the prices in your currency"));
    connect(foot.primary, &QPushButton::clicked, this,
            [&pro, source] { QDesktopServices::openUrl(pro.checkoutUrl(source)); });
}

WhatProAddsSheet::~WhatProAddsSheet() = default;

QWidget* WhatProAddsSheet::buildTable()
{
    const QList<Row> rows = {
        {.name = tr("Look words up in Omnidict"),
         .detail = tr("Suggestions, wildcards, search in definitions, favourites"),
         .free = {},
         .pro = {}},
        {.name = tr("Download dictionaries"),
         .detail = tr("Any of the 600+, and their updates"),
         .free = {},
         .pro = {}},
        {.name = tr("Dictionaries searched at once"),
         .detail = tr("Free: one at a time, switch between them any time"),
         .free = u"1"_s,
         .pro = tr("All")},
        {.name = tr("Quick lookup from any app"),
         .detail = tr("Select a word anywhere and press Ctrl+Alt+D"),
         .free = u"-"_s,
         .pro = {}},
    };
    auto* table = new QWidget(this);
    table->setObjectName(u"proTable"_s);
    table->setAccessibleName(tr("What you get with Free and with Pro"));
    auto* grid = new QGridLayout(table);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(tk::ui::gap::related());
    grid->setVerticalSpacing(0);
    grid->setColumnStretch(0, 1);
    grid->setColumnMinimumWidth(1, tk::ui::scaled(kMarkColumn));
    grid->setColumnMinimumWidth(2, tk::ui::scaled(kMarkColumn));
    const QStringList heads = {tr("What you get"), tr("Free"), tr("Pro")};
    for (int column = 0; column < heads.size(); ++column) {
        grid->addWidget(tk::ui::label(heads.at(column), tk::ui::Role::Label, tk::ui::Tone::Muted, table), 0,
                        column, column == 0 ? Qt::AlignLeft : Qt::AlignRight);
    }
    int at = 1;
    for (const Row& row : rows) {
        grid->setRowMinimumHeight(at, tk::ui::gap::related());
        grid->addWidget(tk::ui::hairline(table), at++, 0, 1, 3, Qt::AlignVCenter);
        grid->addWidget(nameCell(row, table), at, 0);
        grid->addWidget(mark(row.free, table), at, 1, Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(mark(row.pro, table), at, 2, Qt::AlignRight | Qt::AlignVCenter);
        ++at;
    }
    return table;
}

} // namespace omnidict::ui
