#pragma once

#include <QString>

class QWidget;

namespace tk::ui {
class Sheet;
}

namespace omnidict::ui {

/// Opens `sheet` over the window `from` is in, in place of the sheet that is open there, if any:
/// sheets never stack. The sheet is deleted once it has closed.
void openSheet(tk::ui::Sheet* sheet, QWidget* from);
/// Opens `sheet` in the place of `under`, which comes back when `sheet` closes.
void openSheetOver(tk::ui::Sheet* sheet, tk::ui::Sheet* under);
/// The sheet `window` has open, or null.
[[nodiscard]] tk::ui::Sheet* openedSheet(const QWidget* window);

/// A size as people read it: "169 MB", "6.8 MB", "1.0 GB".
[[nodiscard]] QString sizeText(qint64 bytes);
/// "21 of 34 MB": both in the unit of the whole.
[[nodiscard]] QString amountText(qint64 done, qint64 total);
/// "Spanish - English (Wiktionary)" without the provider in brackets.
[[nodiscard]] QString shortName(const QString& name);
/// Who provides a dictionary: what its name has in brackets ("Wiktionary"), else its publisher.
[[nodiscard]] QString providerOf(const QString& name, const QString& publisher);
/// "just now", "2 minutes ago", "3 hours ago", "2 days ago".
[[nodiscard]] QString agoText(qint64 seconds);

} // namespace omnidict::ui
