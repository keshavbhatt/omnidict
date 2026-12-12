#include "core/changelog.h"

#include <QRegularExpression>
#include <QStringList>

using namespace Qt::StringLiterals;

namespace omnidict::core {

namespace {

/// A line without the marks that make code or bold text.
QString plainWords(QString text)
{
    text.remove(u'`');
    text.remove(u"**"_s);
    return text.trimmed();
}

} // namespace

QList<ChangelogRelease> changelogReleases(const QString& markdown)
{
    static const QRegularExpression kHeading(u"^## \\[v?([^\\]]+)\\](.*)$"_s);
    static const QRegularExpression kDate(u"(\\d{4}-\\d{2}-\\d{2})"_s);
    QList<ChangelogRelease> releases;
    for (QString line : markdown.split(u'\n')) {
        if (line.endsWith(u'\r')) {
            line.chop(1);
        }
        const QRegularExpressionMatch m = kHeading.match(line);
        if (!m.hasMatch()) {
            continue;
        }
        const QRegularExpressionMatch date = kDate.match(m.captured(2));
        releases.append(
            {.version = m.captured(1).trimmed(), .date = date.hasMatch() ? date.captured(1) : QString()});
    }
    return releases;
}

QString changelogSection(const QString& markdown, const QString& version)
{
    static const QRegularExpression kHeading(u"^## \\[v?([^\\]]+)\\]"_s);
    static const QRegularExpression kLinkReference(u"^\\[[^\\]]+\\]:\\s*\\S+"_s);
    QStringList body;
    bool inside = false;
    for (QString line : markdown.split(u'\n')) {
        if (line.endsWith(u'\r')) {
            line.chop(1);
        }
        if (line.startsWith(u"## "_s)) {
            if (inside) {
                break;
            }
            const QRegularExpressionMatch m = kHeading.match(line);
            inside = m.hasMatch() && m.captured(1).trimmed() == version;
            continue;
        }
        if (inside && !kLinkReference.match(line).hasMatch()) {
            body << line;
        }
    }
    while (!body.isEmpty() && body.first().trimmed().isEmpty()) {
        body.removeFirst();
    }
    while (!body.isEmpty() && body.last().trimmed().isEmpty()) {
        body.removeLast();
    }
    return body.join(u'\n');
}

ChangelogNotes changelogNotes(const QString& section)
{
    ChangelogNotes notes;
    QString paragraph;
    bool inItem = false; // the last line was part of a list item
    const auto endParagraph = [&] {
        if (!paragraph.isEmpty()) {
            notes.lead.append(paragraph);
            paragraph.clear();
        }
        inItem = false;
    };
    for (const QString& line : section.split(u'\n')) {
        const QString words = plainWords(line);
        if (line.startsWith(u"### "_s)) {
            endParagraph();
            notes.groups.append({.title = plainWords(line.mid(4)), .items = {}});
        } else if (words.isEmpty()) {
            endParagraph();
        } else if (line.startsWith(u"- "_s) && !notes.groups.isEmpty()) {
            notes.groups.last().items.append(plainWords(line.mid(2)));
            inItem = true;
        } else if (inItem) {
            notes.groups.last().items.last() += u' ' + words; // a wrapped item
        } else {
            paragraph += (paragraph.isEmpty() ? QString() : u" "_s) + words;
        }
    }
    endParagraph();
    return notes;
}

} // namespace omnidict::core
