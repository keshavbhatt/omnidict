#include "ui/shortcut_list.h"

#include "tk/ui/buttons.h"

#include <QObject>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

const QList<tk::ui::ShortcutGroup>& shortcutGroups()
{
    static const QList<tk::ui::ShortcutGroup> kGroups = {
        {.id = u"search"_s,
         .name = QObject::tr("Search"),
         .rows =
             {
                 {.id = u"search"_s, .text = QObject::tr("Focus search"), .keys = u"Ctrl+F|Ctrl+K"_s},
                 {.id = u"clear"_s, .text = QObject::tr("Clear search"), .keys = u"Esc"_s},
                 {.id = u"results"_s, .text = QObject::tr("Move to results"), .keys = u"Down"_s},
                 {.id = u"open"_s, .text = QObject::tr("Open entry"), .keys = u"Enter"_s},
                 {.id = u"filter"_s, .text = QObject::tr("Pick dictionary"), .keys = u"Ctrl+L"_s},
             }},
        {.id = u"entry"_s,
         .name = QObject::tr("Entry"),
         .rows =
             {
                 {.id = u"history"_s, .text = QObject::tr("Back, forward"), .keys = u"Alt+Left;Alt+Right"_s},
                 {.id = u"favourite"_s, .text = QObject::tr("Add to favourites"), .keys = u"Ctrl+D"_s},
                 {.id = u"copy"_s, .text = QObject::tr("Copy entry"), .keys = u"Ctrl+Shift+C"_s},
                 {.id = u"text"_s,
                  .text = QObject::tr("Larger text, smaller text"),
                  .keys = u"Ctrl++;Ctrl+-"_s},
                 {.id = u"reset-text"_s, .text = QObject::tr("Reset text size"), .keys = u"Ctrl+0"_s},
             }},
        {.id = u"general"_s,
         .name = QObject::tr("General"),
         .rows =
             {
                 {.id = u"dictionaries"_s, .text = QObject::tr("Dictionaries"), .keys = u"Ctrl+Shift+D"_s},
                 {.id = u"refresh"_s,
                  .text = QObject::tr("Read the catalogue again, in Dictionaries"),
                  .keys = u"F5"_s},
                 {.id = u"settings"_s, .text = QObject::tr("Settings"), .keys = u"Ctrl+,"_s},
                 {.id = u"menu"_s, .text = QObject::tr("Main menu"), .keys = u"F10"_s},
                 {.id = u"shortcuts"_s, .text = QObject::tr("Keyboard shortcuts"), .keys = u"F1|Ctrl+/"_s},
                 {.id = u"quit"_s, .text = QObject::tr("Quit"), .keys = u"Ctrl+Q"_s},
             }},
    };
    return kGroups;
}

QString shortcutKeys(const QString& id)
{
    for (const tk::ui::ShortcutGroup& group : shortcutGroups()) {
        for (const tk::ui::ShortcutRow& row : group.rows) {
            if (row.id == id) {
                return row.keys;
            }
        }
    }
    return {};
}

QList<QKeySequence> shortcutSequences(const QString& id)
{
    return tk::ui::keySequences(shortcutKeys(id));
}

} // namespace omnidict::ui
