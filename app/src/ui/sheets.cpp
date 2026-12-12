#include "ui/sheets.h"

#include "tk/ui/overlays.h"

#include <QLocale>
#include <QWidget>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

void openSheet(tk::ui::Sheet* sheet, QWidget* from)
{
    sheet->open(from->window());
}

void openSheetOver(tk::ui::Sheet* sheet, tk::ui::Sheet* under)
{
    sheet->openOver(under);
}

tk::ui::Sheet* openedSheet(const QWidget* window)
{
    for (tk::ui::Sheet* sheet : window->findChildren<tk::ui::Sheet*>()) {
        if (sheet->isOpen() && sheet->isVisible()) {
            return sheet;
        }
    }
    return nullptr;
}

QString sizeText(qint64 bytes)
{
    // Decimal units, as stores and file managers write them: "169 MB", one digit under 10.
    constexpr qint64 kMega = 1'000'000;
    constexpr qint64 kGiga = 1'000'000'000;
    const bool oneDigit = bytes >= kGiga || bytes < 10 * kMega;
    return QLocale().formattedDataSize(bytes, oneDigit ? 1 : 0, QLocale::DataSizeSIFormat);
}

QString amountText(qint64 done, qint64 total)
{
    constexpr double kMega = 1e6;
    if (total < static_cast<qint64>(10 * kMega)) {
        QString part = sizeText(done);
        const QString whole = sizeText(total);
        const QString unit = whole.section(QChar::Space, -1);
        if (part.endsWith(unit)) {
            part.chop(unit.size()); // "4.2 of 8.4 MB": the unit once
        }
        return QObject::tr("%1 of %2").arg(part.trimmed(), whole);
    }
    return QObject::tr("%1 of %2 MB")
        .arg(QLocale().toString(qRound(static_cast<double>(done) / kMega)),
             QLocale().toString(qRound(static_cast<double>(total) / kMega)));
}

QString shortName(const QString& name)
{
    const qsizetype open = name.lastIndexOf(u" ("_s);
    return open > 0 && name.endsWith(u')') ? name.left(open) : name;
}

QString providerOf(const QString& name, const QString& publisher)
{
    const qsizetype open = name.lastIndexOf(u" ("_s);
    return open > 0 && name.endsWith(u')') ? name.sliced(open + 2).chopped(1) : publisher;
}

QString agoText(qint64 seconds)
{
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 60 * kMinute;
    constexpr qint64 kDay = 24 * kHour;
    // Plurals by hand: without a translation loaded, %n forms render literally.
    if (seconds < kMinute) {
        return QObject::tr("just now");
    }
    if (seconds < kHour) {
        const qint64 minutes = seconds / kMinute;
        return minutes == 1 ? QObject::tr("1 minute ago") : QObject::tr("%1 minutes ago").arg(minutes);
    }
    if (seconds < kDay) {
        const qint64 hours = seconds / kHour;
        return hours == 1 ? QObject::tr("1 hour ago") : QObject::tr("%1 hours ago").arg(hours);
    }
    const qint64 days = seconds / kDay;
    return days == 1 ? QObject::tr("1 day ago") : QObject::tr("%1 days ago").arg(days);
}

} // namespace omnidict::ui
