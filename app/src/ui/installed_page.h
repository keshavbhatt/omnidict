#pragma once

#include "core/catalog.h"
#include "services/dictionary_manager.h"
#include "services/lookup_service.h"
#include "services/pro_status.h"

#include <QHash>
#include <QList>
#include <QPointer>
#include <QWidget>

class QLabel;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;

namespace tk::ui {
class ListRow;
class StatusLine;
} // namespace tk::ui

namespace omnidict::core {
class Settings;
}

namespace omnidict::ui {

class DownloadPace;
class StatePane;

/// The Installed tab of Dictionaries (mocks/dictionaries.html): every installed dictionary in
/// search order, with its switch, its update and More (move, show in folder, remove). Order and
/// switches are written to the settings at once. Nothing installed: the way to Available.
class InstalledPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(InstalledPage)

public:
    InstalledPage(services::DictionaryManager& manager, core::Settings& settings, QString dictionariesRoot,
                  QWidget* parent = nullptr);
    ~InstalledPage() override;

    void setInstalled(const QList<services::DictionaryInfo>& installed);
    [[nodiscard]] const QList<services::DictionaryInfo>& installed() const { return m_installed; }
    /// Microsoft Store build: on Free switching on a second dictionary only asks (proAsked).
    void setProStatus(services::ProStatus* pro) { m_pro = pro; }
    /// Redraws the rows: the catalogue, the order or the switches changed elsewhere.
    void refresh();
    /// How many installed dictionaries have a newer version in the catalogue.
    [[nodiscard]] int updateCount() const;

Q_SIGNALS:
    /// Free, and another dictionary is on: `dictId` stays off until the question is answered.
    void proAsked(const QString& dictId);
    void removeAsked(const QString& dictId);
    void browseRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void rebuild();
    [[nodiscard]] QWidget* buildRow(const services::DictionaryInfo& info, bool several);
    void addRowMenu(tk::ui::ListRow* row, const services::DictionaryInfo& info, bool several);
    /// The note, the ring, Update, Try again and Cancel, for where its update stands.
    void refreshRow(const QString& dictId);
    void refreshSwitches();
    void switchOne(const QString& dictId, bool on);
    void move(const QString& dictId, int direction);
    void dragTo(tk::ui::ListRow* row, int y);
    void writeOrder();
    void refreshWords();
    [[nodiscard]] QStringList orderedIds() const;
    [[nodiscard]] const services::DictionaryInfo* find(const QString& dictId) const;

    services::DictionaryManager& m_manager;
    core::Settings& m_settings;
    QPointer<services::ProStatus> m_pro;
    QString m_root;
    QList<services::DictionaryInfo> m_installed;
    DownloadPace* m_pace;

    QStackedWidget* m_stack;
    QScrollArea* m_scroll;
    QVBoxLayout* m_rows;
    QHash<QString, tk::ui::ListRow*> m_rowOf;
    tk::ui::StatusLine* m_orderHint = nullptr;
    QLabel* m_use = nullptr;
    StatePane* m_empty;
    bool m_narrow = false; ///< no room for the version beside Update; its tooltip has it
};

/// The catalogue's entry for `info` when it is newer than the installed version, else null.
[[nodiscard]] const core::CatalogEntry* newerVersion(const core::Catalog& catalog,
                                                     const services::DictionaryInfo& info);

} // namespace omnidict::ui
