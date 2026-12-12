#include "ui/theme.h"

#include "core/settings.h"
#include "tk/ui/style.h"

#include <QApplication>
#include <QFont>
#include <QFontInfo>
#include <QIconEngine>
#include <QPainter>
#include <QPointer>
#include <QSvgRenderer>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr qreal kReadingScale = 1.15; // mocks/od/od.css .od-entry

tk::ui::Theme moduleTheme(core::Theme theme)
{
    switch (theme) {
    case core::Theme::System:
        return tk::ui::Theme::System;
    case core::Theme::Light:
        return tk::ui::Theme::Light;
    case core::Theme::Dark:
        break;
    }
    return tk::ui::Theme::Dark;
}

core::Theme storedTheme(tk::ui::Theme theme)
{
    switch (theme) {
    case tk::ui::Theme::System:
        return core::Theme::System;
    case tk::ui::Theme::Light:
        return core::Theme::Light;
    case tk::ui::Theme::Dark:
        break;
    }
    return core::Theme::Dark;
}

/// The book within the icon's 128 by 128 page.
constexpr QRectF kBook(16, 18, 96, 96);

class BookEngine : public QIconEngine
{
public:
    void paint(QPainter* painter, const QRect& rect, QIcon::Mode /*mode*/, QIcon::State /*state*/) override
    {
        QSvgRenderer icon(u":/icons/hicolor/scalable/apps/com.ktechpit.omnidict.svg"_s);
        icon.setViewBox(kBook);
        icon.render(painter, QRectF(rect));
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap drawn(size);
        drawn.fill(Qt::transparent);
        QPainter painter(&drawn);
        paint(&painter, drawn.rect(), mode, state);
        return drawn;
    }
    [[nodiscard]] QIconEngine* clone() const override { return new BookEngine; }
};

/// Chinese, Japanese, Korean and Devanagari text falls back to sans-serif faces when the desktop
/// has them; left to itself fontconfig may pick a serif one.
void addFallbackFaces()
{
    QFont font = QApplication::font();
    // The resolved face, not an alias such as "Sans Serif": an alias in a family
    // list would hand Latin text to the first CJK face too.
    QStringList families = {QFontInfo(font).family()};
    families << u"Noto Sans CJK SC"_s << u"Noto Sans CJK JP"_s << u"Noto Sans CJK TC"_s
             << u"Noto Sans CJK KR"_s << u"Source Han Sans SC"_s << u"Source Han Sans CN"_s
             << u"Source Han Sans JP"_s << u"Source Han Sans"_s << u"WenQuanYi Micro Hei"_s
             << u"Noto Sans Devanagari"_s;
    font.setFamilies(families);
    QApplication::setFont(font);
}

} // namespace

void applyTheme(QApplication& app, core::Settings& settings)
{
    addFallbackFaces();
    tk::ui::Config config;
    config.appName = u"Omnidict"_s;
    config.brand.brand = QColor(0x1C71D8);
    config.brand.brandOnDark = QColor(0x62A0EA);
    config.mood = tk::ui::Mood::Refined;
    const QPointer<core::Settings> store(&settings);
    config.storeTheme = [store](tk::ui::Theme chosen) {
        if (store) {
            store->setTheme(storedTheme(chosen));
        }
    };
    config.storeTextSize = [store](qreal size) {
        if (store) {
            store->setTextSize(size);
        }
    };
    tk::ui::init(app, config);
    tk::ui::setTheme(moduleTheme(settings.theme()));
    tk::ui::setTextSize(settings.textSize());
}

AppColors appColors()
{
    if (tk::ui::isDark()) {
        return {.headword = QColor(0x78AEED), .pattern = QColor(0x5CCB84), .warm = QColor(0xFFA348)};
    }
    return {.headword = QColor(0x1A5FB4), .pattern = QColor(0x1B7F38), .warm = QColor(0xC64600)};
}

QColor listShade()
{
    return tk::ui::isDark() ? tk::ui::tokens().panel : tk::ui::tokens().bg;
}

QColor entryShade()
{
    return tk::ui::isDark() ? tk::ui::tokens().bg : tk::ui::tokens().panel;
}

int entryPixels(int percent)
{
    const qreal body = QFontInfo(tk::ui::font(tk::ui::Role::Body)).pixelSize();
    return qRound(body * kReadingScale * percent / core::Settings::kDefaultEntryTextPercent);
}

QIcon appIcon()
{
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
        icon.addFile(u":/icons/hicolor/%1x%1/apps/com.ktechpit.omnidict.png"_s.arg(size));
    }
    return icon;
}

QIcon appPicture()
{
    return QIcon(new BookEngine);
}

} // namespace omnidict::ui
