#include "ui/whats_new_sheet.h"

#include "core/changelog.h"
#include "core/settings.h"

#include <QFile>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

QString bundledChangelog()
{
    QFile file(u":/text/CHANGELOG.md"_s);
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}

tk::ui::WhatsNewSheet* makeWhatsNewSheet(const QString& markdown, const QString& version, QWidget* parent)
{
    QList<tk::ui::Release> releases;
    int current = 0;
    for (const core::ChangelogRelease& heading : core::changelogReleases(markdown)) {
        const core::ChangelogNotes notes =
            core::changelogNotes(core::changelogSection(markdown, heading.version));
        tk::ui::Release release;
        release.version = heading.version;
        release.intro = notes.lead.join(u' ');
        for (const core::ChangelogGroup& group : notes.groups) {
            release.groups.append({.heading = group.title, .items = group.items});
        }
        if (heading.version == version) {
            current = static_cast<int>(releases.size());
        }
        releases.append(release);
    }
    auto* sheet = new tk::ui::WhatsNewSheet(releases, parent);
    sheet->setObjectName(u"whatsNewSheet"_s);
    if (!releases.isEmpty()) {
        sheet->setCurrentRelease(current);
    }
    return sheet;
}

bool shouldShowWhatsNew(const core::Settings& settings, const QString& currentVersion)
{
    const QString seen = settings.whatsNewSeenVersion();
    return !seen.isEmpty() && seen != currentVersion;
}

} // namespace omnidict::ui
