#include "ui/diagnostics.h"

#include "tk/ui/shared.h"

#include <QCoreApplication>
#include <QStringList>
#include <QSysInfo>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

QString diagnosticsText(const QList<services::DictionaryInfo>& dictionaries)
{
    // The shared lines name the packaging, the Qt version and the desktop.
    QStringList lines = tk::ui::reportDetails(QCoreApplication::applicationName() + u' ' +
                                              QCoreApplication::applicationVersion());
    lines << u"%1, kernel %2, %3"_s.arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion(),
                                        QSysInfo::currentCpuArchitecture());
    QStringList installed;
    for (const services::DictionaryInfo& dictionary : dictionaries) {
        installed << dictionary.name + u' ' + dictionary.version;
    }
    lines << (installed.isEmpty() ? u"Dictionaries: none installed"_s
                                  : u"Dictionaries: "_s + installed.join(u", "_s));
    return lines.join(u'\n');
}

} // namespace omnidict::ui
