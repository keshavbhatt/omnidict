#include "ui/about_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/lists.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/diagnostics.h"
#include "ui/shortcut_list.h"
#include "ui/theme.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <AppCatalog.h>
#include <AppLinks.h>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kAboutApps = 2;
constexpr int kAppIconPixels = 108; // drawn at 36 px, sharp up to three times that
const QString kProductUrl = u"https://ktechpit.com/USS/public/product.php?slug=omnidict"_s;
const QString kSourceUrl = u"https://github.com/keshavbhatt/omnidict"_s;
const QString kContactUrl = u"mailto:connect@ktechpit.com"_s;

struct OpenSourcePart
{
    QString name;
    QString license;
    QString url;
};

const QList<OpenSourcePart>& openSourceParts()
{
    static const QList<OpenSourcePart> kParts = {
        {.name = u"Omnidict"_s,
         .license = QObject::tr("GNU General Public License v3 or later"),
         .url = u"https://www.gnu.org/licenses/gpl-3.0.html"_s},
        {.name = u"Qt 6"_s,
         .license = QObject::tr("GNU Lesser General Public License v3"),
         .url = u"https://www.gnu.org/licenses/lgpl-3.0.html"_s},
        {.name = u"SQLite"_s,
         .license = QObject::tr("Public domain"),
         .url = u"https://www.sqlite.org/copyright.html"_s},
        {.name = u"ICU"_s,
         .license = QObject::tr("Unicode License"),
         .url = u"https://www.unicode.org/license.txt"_s},
        {.name = u"zstd"_s,
         .license = QObject::tr("BSD License"),
         .url = u"https://github.com/facebook/zstd/blob/dev/LICENSE"_s},
        {.name = u"KtechpitApps"_s,
         .license = QObject::tr("MIT License"),
         .url = u"https://github.com/keshavbhatt/ktechpit-apps/blob/main/LICENSE"_s},
        {.name = u"Lucide icons"_s,
         .license = QObject::tr("ISC License, the Feather part MIT"),
         .url = u"https://github.com/lucide-icons/lucide/blob/main/LICENSE"_s},
    };
    return kParts;
}

/// Another Ktechpit app as the shared sheets show it: its own icon, the one it has in the stores.
tk::ui::OtherApp otherApp(const ktechpit::AppInfo& app, const QString& place)
{
    const ktechpit::AppCatalog* catalog = ktechpit::AppCatalog::instance();
    tk::ui::OtherApp other;
    other.icon = u"package"_s;
    other.name = app.name;
    other.line = app.summary;
    other.url = ktechpit::AppLinks::pageUrl(app, catalog->config().source, place);
    other.picture = QIcon(catalog->icon(app, kAppIconPixels));
    other.id = app.id;
    return other;
}

void openLink(const QString& link)
{
    QDesktopServices::openUrl(QUrl(link));
}

/// Each installed dictionary with its credit, its version under it.
QWidget* dictionaryCredits(const QList<services::DictionaryInfo>& dictionaries)
{
    auto* page = new QWidget;
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::groups());
    if (dictionaries.isEmpty()) {
        column->addWidget(tk::ui::label(QObject::tr("No dictionaries are installed."), tk::ui::Role::Body,
                                        tk::ui::Tone::Muted, page));
    }
    const QLocale locale;
    for (const services::DictionaryInfo& dictionary : dictionaries) {
        auto* block = new QVBoxLayout;
        block->setSpacing(tk::ui::gap::tight());
        QLabel* name = tk::ui::label(dictionary.name, tk::ui::Role::BodyStrong, tk::ui::Tone::Text, page);
        name->setWordWrap(true);
        block->addWidget(name);
        QLabel* credit = tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, page);
        credit->setObjectName(u"credit_"_s + dictionary.dictId);
        credit->setTextFormat(Qt::RichText);
        credit->setText(creditHtml(dictionary));
        credit->setWordWrap(true);
        credit->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
        QObject::connect(credit, &QLabel::linkActivated, page, &openLink);
        block->addWidget(credit);
        block->addWidget(tk::ui::label(QObject::tr("Version %1, %2 entries")
                                           .arg(dictionary.version, locale.toString(dictionary.entryCount)),
                                       tk::ui::Role::Small, tk::ui::Tone::Muted, page));
        column->addLayout(block);
    }
    column->addStretch(1);
    return page;
}

QWidget* openSourceList()
{
    auto* page = new QWidget;
    QVBoxLayout* column = tk::ui::listColumn(page);
    for (const OpenSourcePart& part : openSourceParts()) {
        auto* row = new tk::ui::ListRow(part.name, page);
        row->setNote(part.license);
        QPushButton* read =
            tk::ui::button(QObject::tr("Read"), tk::ui::Kind::Flat, tk::ui::Size::Small, {}, row);
        read->setToolTip(QObject::tr("Read the licence of %1").arg(part.name));
        read->setAccessibleName(read->toolTip());
        QObject::connect(read, &QPushButton::clicked, row, [url = part.url] { openLink(url); });
        row->addAction(read);
        column->addWidget(row);
    }
    column->addStretch(1);
    return page;
}

} // namespace

QUrl donateUrl()
{
    return {u"https://www.paypal.com/paypalme/keshavnrj/10"_s};
}

tk::ui::AboutSheet* makeAboutSheet(const QList<services::DictionaryInfo>& dictionaries, QWidget* parent)
{
    tk::ui::AboutInfo info;
    info.appName = u"Omnidict"_s;
    info.version = QCoreApplication::applicationVersion();
    info.picture = appPicture();
    info.versionDetails = diagnosticsText(dictionaries);
    info.shortcutsKey = shortcutSequences(u"shortcuts"_s).value(0);
    info.line = QObject::tr("Offline dictionaries for every language.");
    info.madeBy = QObject::tr("Made by Keshav Bhatt (Ktechpit).");
    info.links = {{.icon = {}, .text = QObject::tr("Product page"), .url = QUrl(kProductUrl)},
                  {.icon = {}, .text = QObject::tr("Source code"), .url = QUrl(kSourceUrl)},
                  {.icon = {}, .text = QObject::tr("Donate"), .url = donateUrl()},
                  {.icon = {}, .text = QObject::tr("Contact"), .url = QUrl(kContactUrl)}};
    if (ktechpit::AppCatalog::instance() != nullptr) {
        for (const ktechpit::AppInfo& app : ktechpit::AppCatalog::instance()->randomApps(kAboutApps)) {
            info.moreApps.append(otherApp(app, u"about"_s));
        }
        info.allApps = true;
    }
    auto* sheet = new tk::ui::AboutSheet(info, parent);
    sheet->setObjectName(u"aboutSheet"_s);
    QObject::connect(sheet, &tk::ui::AboutSheet::linkActivated, sheet,
                     [](const QUrl& url) { QDesktopServices::openUrl(url); });
    QPushButton* credits = tk::ui::button(QObject::tr("Credits and licences"), tk::ui::Kind::Link,
                                          tk::ui::Size::Default, {}, sheet);
    credits->setObjectName(u"creditsButton"_s);
    credits->setToolTip(QObject::tr("Where each dictionary comes from, and the parts Omnidict is made with"));
    sheet->addFootLead(credits);
    return sheet;
}

QString creditHtml(const services::DictionaryInfo& dictionary)
{
    const QString licence = dictionary.licenseUrl.isEmpty()
                                ? dictionary.license.toHtmlEscaped()
                                : tk::ui::inlineLink(dictionary.licenseUrl, dictionary.license);
    QString by = dictionary.attribution.trimmed();
    if (!by.endsWith(u'.')) {
        by += u'.';
    }
    QString credit = QObject::tr("%1 Licence: %2").arg(by.toHtmlEscaped(), licence);
    if (!dictionary.sourceUrl.isEmpty()) {
        // Named by its site; a dictionary built before schema 3 records none.
        const QString site = QUrl(dictionary.sourceUrl).host();
        credit +=
            QObject::tr(". Source: %1")
                .arg(tk::ui::inlineLink(dictionary.sourceUrl, site.isEmpty() ? dictionary.sourceUrl : site));
    }
    return credit;
}

tk::ui::Sheet* makeCreditsSheet(const QList<services::DictionaryInfo>& dictionaries, QWidget* parent)
{
    auto* sheet = new tk::ui::Sheet(QObject::tr("Credits and licences"), parent, tk::ui::SheetWidth::Medium);
    sheet->setObjectName(u"creditsSheet"_s);
    auto* tabs = new tk::ui::Tabs({QObject::tr("Dictionaries"), QObject::tr("Open source")}, sheet);
    auto* pages = new QStackedWidget(sheet);
    pages->addWidget(dictionaryCredits(dictionaries));
    pages->addWidget(openSourceList());
    QObject::connect(tabs, &tk::ui::Tabs::currentChanged, pages, &QStackedWidget::setCurrentIndex);
    sheet->body()->addWidget(tabs);
    sheet->body()->addWidget(pages, 1);
    sheet->setCloseFoot();
    return sheet;
}

tk::ui::MoreAppsSheet* makeMoreAppsSheet(const QString& place, QWidget* parent)
{
    auto* sheet = new tk::ui::MoreAppsSheet(parent);
    sheet->setObjectName(u"moreAppsSheet"_s);
    ktechpit::AppCatalog* catalog = ktechpit::AppCatalog::instance();
    if (catalog == nullptr) {
        return sheet;
    }
    const auto count = [catalog] {
        const qsizetype apps = catalog->allApps().size();
        return apps == 1 ? QObject::tr("1 app.") : QObject::tr("%1 apps.").arg(apps);
    };
    // Filled again when the list changes or an icon arrives; the search typed stays.
    const auto fill = [sheet, catalog, place] {
        QList<tk::ui::OtherApp> apps;
        for (const ktechpit::AppInfo& app : catalog->allApps()) {
            tk::ui::OtherApp other = otherApp(app, place);
            other.installed = ktechpit::AppLinks::isInstalled(app);
            apps.append(other);
        }
        sheet->setApps(apps);
    };
    const auto refreshing = [sheet] {
        sheet->setRefreshing(true);
        sheet->setStatus(QObject::tr("Getting the latest list..."));
    };
    fill();
    if (catalog->isRefreshing()) {
        refreshing();
    } else {
        sheet->setStatus(count());
    }
    QObject::connect(catalog, &ktechpit::AppCatalog::changed, sheet, fill);
    QObject::connect(catalog, &ktechpit::AppCatalog::iconReady, sheet, fill);
    QObject::connect(sheet, &tk::ui::MoreAppsSheet::refreshRequested, sheet, [refreshing, catalog] {
        refreshing();
        catalog->refresh();
    });
    QObject::connect(catalog, &ktechpit::AppCatalog::refreshFinished, sheet, [sheet, count](bool ok) {
        sheet->setRefreshing(false);
        sheet->setStatus(ok ? QObject::tr("Up to date: %1").arg(count())
                            : QObject::tr("Could not reach ktechpit.com; showing the saved list."));
    });
    QObject::connect(sheet, &tk::ui::MoreAppsSheet::getRequested, sheet, [catalog, place](const QString& id) {
        for (const ktechpit::AppInfo& app : catalog->allApps()) {
            if (app.id == id) {
                ktechpit::AppLinks::openGet(app, place);
                return;
            }
        }
    });
    QObject::connect(sheet, &tk::ui::MoreAppsSheet::linkActivated, sheet,
                     [](const QUrl& url) { QDesktopServices::openUrl(url); });
    return sheet;
}

} // namespace omnidict::ui
