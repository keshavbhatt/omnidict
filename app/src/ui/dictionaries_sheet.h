#pragma once

#include "services/lookup_service.h"
#include "services/pro_status.h"
#include "tk/ui/overlays.h"

#include <QList>
#include <QPointer>

class QPushButton;
class QStackedWidget;

namespace tk::ui {
class Tabs;
}

namespace omnidict::core {
class Settings;
}

namespace omnidict::services {
class DictionaryManager;
}

namespace omnidict::ui {

class AvailablePage;
class InstalledPage;

/// Dictionaries (mocks/dictionaries.html, dictionaries-available.html): what is installed, and
/// the catalogue, as two tabs of one sheet. The installed list comes from the caller, which
/// reopens the dictionaries after each change and calls setInstalled().
class DictionariesSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DictionariesSheet)

public:
    enum Tab
    {
        Installed,
        Available,
    };

    DictionariesSheet(services::DictionaryManager& manager, core::Settings& settings,
                      const QList<services::DictionaryInfo>& installed, const QString& dictionariesRoot,
                      QWidget* parent = nullptr);
    ~DictionariesSheet() override;

    void setInstalled(const QList<services::DictionaryInfo>& installed);
    /// Microsoft Store build: switching on a second dictionary asks on Free.
    void setProStatus(services::ProStatus* pro);
    void showTab(Tab tab);

Q_SIGNALS:
    /// What Pro adds, from the question: the caller shows that sheet in place of this one.
    void whatProAddsRequested();

protected:
    /// The pages scroll by themselves, so they give way in a low window, never the sheet.
    void fitInto(int wanted, int room) override;

private:
    void buildFoot();
    void refreshFoot();
    /// The line beside the buttons: what the check for updates found, or the catalogue's age.
    void showUpdatesLine();
    void showCatalogueLine(bool failed);
    void refreshTabs();
    void checkForUpdates();
    void refreshCatalogue();
    void onCatalogueRead(const QString& failure);
    void askToRemove(const QString& dictId);
    void askForPro(const QString& dictId);
    [[nodiscard]] QString nameOf(const QString& dictId) const;

    enum class Check
    {
        None,
        Running,
        Done,
        Failed,
    };

    services::DictionaryManager& m_manager;
    core::Settings& m_settings;
    QPointer<services::ProStatus> m_pro;
    QString m_failure; ///< the last read of the catalogue failed, and why
    Check m_check = Check::None;

    tk::ui::Tabs* m_tabs;
    QStackedWidget* m_pages;
    InstalledPage* m_installed;
    AvailablePage* m_available;
    QPushButton* m_checkUpdates = nullptr;
    QPushButton* m_refresh = nullptr;
};

} // namespace omnidict::ui
