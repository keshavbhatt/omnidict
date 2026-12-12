#include "core/settings.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace omnidict::core;

class TestSettings : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;

    [[nodiscard]] QString iniPath(const QString& name) const { return m_dir.filePath(name + u".ini"_s); }

private Q_SLOTS:
    void defaults()
    {
        const Settings settings(iniPath(u"defaults"_s));
        QCOMPARE(settings.theme(), Theme::System);
        QCOMPARE(settings.entryTextPercent(), 100);
        QCOMPARE(settings.textSize(), 1.0);
        QVERIFY(settings.showBestMatch());
        QVERIFY(settings.searchDefinitions());
        QVERIFY(settings.suggestSpellings());
        QVERIFY(settings.rememberHistory());
        QVERIFY(settings.dictionaryFilter().isEmpty());
        QVERIFY(settings.whatsNewSeenVersion().isEmpty());
        QVERIFY(settings.windowGeometry().isEmpty());
        QVERIFY(!settings.quickLookupNoKeyNoticeShown());
        QVERIFY(settings.keepInTray()); // mocks/tray.html note 4
        QVERIFY(!settings.startAtLogin());
        QVERIFY(!settings.trayNoticeShown());
    }

    void valuesSurviveARestart()
    {
        {
            Settings settings(iniPath(u"restart"_s));
            settings.setTheme(Theme::Dark);
            settings.setEntryTextPercent(120);
            settings.setTextSize(1.25);
            settings.setSuggestSpellings(false);
            settings.setDictionaryFilter(u"wikt-es-en"_s);
            settings.setWhatsNewSeenVersion(u"0.1.0"_s);
            settings.setQuickLookupNoKeyNoticeShown(true);
            settings.setKeepInTray(false);
            settings.setStartAtLogin(true);
            settings.setTrayNoticeShown(true);
        }
        const Settings settings(iniPath(u"restart"_s));
        QCOMPARE(settings.theme(), Theme::Dark);
        QCOMPARE(settings.entryTextPercent(), 120);
        QCOMPARE(settings.textSize(), 1.25);
        QVERIFY(!settings.suggestSpellings());
        QCOMPARE(settings.dictionaryFilter(), u"wikt-es-en"_s);
        QCOMPARE(settings.whatsNewSeenVersion(), u"0.1.0"_s);
        QVERIFY(settings.quickLookupNoKeyNoticeShown());
        QVERIFY(!settings.keepInTray());
        QVERIFY(settings.startAtLogin());
        QVERIFY(settings.trayNoticeShown());
    }

    void settersSignalOnlyRealChanges()
    {
        Settings settings(iniPath(u"signals"_s));
        QSignalSpy theme(&settings, &Settings::themeChanged);
        QSignalSpy search(&settings, &Settings::searchOptionsChanged);
        QSignalSpy filter(&settings, &Settings::dictionaryFilterChanged);
        QSignalSpy history(&settings, &Settings::rememberHistoryChanged);
        settings.setTheme(Theme::System); // the default already
        QCOMPARE(theme.size(), 0);
        settings.setTheme(Theme::Light);
        settings.setTheme(Theme::Light);
        QCOMPARE(theme.size(), 1);
        settings.setShowBestMatch(false);
        settings.setSearchDefinitions(false);
        settings.setSuggestSpellings(true);
        QCOMPARE(search.size(), 2);
        settings.setDictionaryFilter(u"wikt-en"_s);
        QCOMPARE(filter.size(), 1);
        settings.setRememberHistory(false);
        QCOMPARE(history.size(), 1);
    }

    void dictionaryPreferencesRoundTrip()
    {
        {
            Settings settings(iniPath(u"dicts"_s));
            QSignalSpy changed(&settings, &Settings::dictionaryPreferencesChanged);
            settings.setDictionaryOrder({u"wikt-hi-en"_s, u"wikt-en"_s});
            settings.setDisabledDictionaries({u"wikt-es-en"_s});
            settings.setDisabledDictionaries({u"wikt-es-en"_s});
            QCOMPARE(changed.size(), 2);
        }
        const Settings settings(iniPath(u"dicts"_s));
        QCOMPARE(settings.dictionaryOrder(), (QStringList{u"wikt-hi-en"_s, u"wikt-en"_s}));
        QCOMPARE(settings.disabledDictionaries(), QStringList{u"wikt-es-en"_s});
    }

    void textSizeIsClamped()
    {
        Settings settings(iniPath(u"size"_s));
        QSignalSpy size(&settings, &Settings::entryTextPercentChanged);
        settings.setEntryTextPercent(1000);
        QCOMPARE(settings.entryTextPercent(), Settings::kMaxEntryTextPercent);
        settings.setEntryTextPercent(1);
        QCOMPARE(settings.entryTextPercent(), Settings::kMinEntryTextPercent);
        QCOMPARE(size.size(), 2);
        settings.setTextSize(9);
        QCOMPARE(settings.textSize(), 1.5);
        settings.setTextSize(0.2);
        QCOMPARE(settings.textSize(), 1.0);
    }

    void aSizeInPixelsCarriesOverAsAPercentage()
    {
        const QString path = iniPath(u"pixels"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("[appearance]\nentryTextSize=16\n");
        }
        {
            Settings settings(path);
            QCOMPARE(settings.entryTextPercent(), 107);
            // The keys go to whole steps from there.
            settings.stepEntryText(1);
            QCOMPARE(settings.entryTextPercent(), 110);
            settings.stepEntryText(-1);
            QCOMPARE(settings.entryTextPercent(), 100);
        }
        // Back at 100% the old pixels do not return.
        const Settings settings(path);
        QCOMPARE(settings.entryTextPercent(), 100);
    }

    void aDamagedThemeFallsBackToSystem()
    {
        const QString path = iniPath(u"damaged"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("[appearance]\ntheme=42\nentryTextSize=9999\ntextSize=large\n");
        }
        const Settings settings(path);
        QCOMPARE(settings.theme(), Theme::System);
        QCOMPARE(settings.entryTextPercent(), Settings::kMaxEntryTextPercent);
        QCOMPARE(settings.textSize(), 1.0);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
