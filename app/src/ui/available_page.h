#pragma once

#include "core/catalog.h"
#include "services/dictionary_manager.h"
#include "services/lookup_service.h"
#include "services/pro_status.h"

#include <QHash>
#include <QList>
#include <QPointer>
#include <QWidget>

class QComboBox;
class QHBoxLayout;
class QLineEdit;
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

/// The Available tab of Dictionaries (mocks/dictionaries-available.html): the catalogue, with a
/// search, From, To and Provider, and for each dictionary its download or its state. Rows are
/// built in batches, only while the page shows; a download refreshes its own row alone.
class AvailablePage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AvailablePage)

public:
    AvailablePage(services::DictionaryManager& manager, core::Settings& settings, QWidget* parent = nullptr);
    ~AvailablePage() override;

    void setInstalled(const QList<services::DictionaryInfo>& installed);
    /// Microsoft Store build: on Free one dictionary is searched at a time, so an installed one
    /// that is off offers "Use this one".
    void setProStatus(services::ProStatus* pro);
    /// Why the last read of the catalogue failed, a sentence; empty when it did not.
    void setFailure(const QString& reason);
    /// How many dictionaries the filters leave.
    [[nodiscard]] qsizetype shownCount() const { return m_shownCount; }
    /// Whether the list is there (and not "Reading the catalogue..." or why it could not be read).
    [[nodiscard]] bool hasCatalogue() const;

Q_SIGNALS:
    void shownCountChanged();
    void retryRequested();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    [[nodiscard]] QWidget* buildFilters();
    QComboBox* addFilter(QHBoxLayout* row, const QString& label, const QString& name) const;
    void clearFilters();
    /// Refills From, To and Provider from the catalogue, keeping their choices.
    void refreshFilters();
    [[nodiscard]] bool matchesFilters(const core::CatalogEntry& entry) const;

    void onCatalogChanged();
    /// The list, or what the page says instead.
    void refreshState();
    void rebuild();
    void appendRows(qsizetype count);
    void scheduleBatch();
    [[nodiscard]] QWidget* buildRow(const core::CatalogEntry& entry);
    void refreshRow(const QString& dictId);
    void refreshAllRows();
    /// Fills the row's right-hand column, and its note, for where the dictionary stands.
    void showDownload(tk::ui::ListRow* row, QHBoxLayout* action, const services::DownloadStatus& status);
    void showIdle(tk::ui::ListRow* row, QHBoxLayout* action, const core::CatalogEntry& entry);
    void addButton(QHBoxLayout* action, const QString& text, const QString& name, const QString& tip,
                   const std::function<void()>& act);
    void addCancel(QHBoxLayout* action, const QString& dictId);
    void download(const core::CatalogEntry& entry);
    void useInstead(const QString& dictId);
    void fitColumns();
    [[nodiscard]] bool isFree() const;
    [[nodiscard]] QString installedVersion(const QString& dictId) const;

    services::DictionaryManager& m_manager;
    core::Settings& m_settings;
    QPointer<services::ProStatus> m_pro;
    DownloadPace* m_pace;
    QList<services::DictionaryInfo> m_installed;
    QString m_failure;

    // Filled by buildFilters(), so before m_filters.
    QLineEdit* m_search = nullptr;
    QComboBox* m_from = nullptr;
    QComboBox* m_to = nullptr;
    QComboBox* m_provider = nullptr;
    QWidget* m_filters;
    tk::ui::StatusLine* m_freeNote;
    QStackedWidget* m_stack;
    QScrollArea* m_scroll;
    QWidget* m_list;
    QVBoxLayout* m_blocks;
    StatePane* m_state;

    QList<core::CatalogEntry> m_catalogShown; ///< what the filters and rows were made from
    QList<core::CatalogEntry> m_toBuild;      ///< the rows the last rebuild chose
    qsizetype m_built = 0;                    ///< how many of them exist
    qsizetype m_shownCount = 0;
    int m_generation = 0;     ///< a pending batch of an older rebuild stops
    int m_keepPosition = 0;   ///< the scroll position the rebuild keeps
    int m_placedPosition = 0; ///< the one last set by a batch; anything else is the reader's
    bool m_stale = true;      ///< rows to build when the page is next shown
    bool m_narrow = false;    ///< no room for the entries column

    struct Row
    {
        tk::ui::ListRow* row = nullptr;
        QWidget* entries = nullptr;
        QHBoxLayout* action = nullptr;
        core::CatalogEntry entry;
    };
    QHash<QString, Row> m_rows;
    /// Installed during this visit, before the caller has reopened the dictionaries.
    QHash<QString, QString> m_pendingVersion;
    QHash<QString, QString> m_justInstalled;
};

} // namespace omnidict::ui
