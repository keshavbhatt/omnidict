#pragma once

#include "core/catalog.h"

#include <QHash>
#include <QWidget>

class QPushButton;
class QVBoxLayout;

namespace tk::ui {
class ProgressLine;
}

namespace omnidict::services {
class DictionaryManager;
struct DownloadStatus;
} // namespace omnidict::services

namespace omnidict::ui {

class DownloadPace;
class StatePane;

/// What the window shows while no dictionary is installed (mocks/main-no-dictionaries.html): up
/// to three suggested dictionaries from the catalogue, each downloaded from its card, and the way
/// to all of them.
class FirstRunPanel : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FirstRunPanel)

public:
    explicit FirstRunPanel(services::DictionaryManager& manager, QWidget* parent = nullptr);
    ~FirstRunPanel() override;

Q_SIGNALS:
    /// "Browse all dictionaries": the Dictionaries sheet, on its Available tab.
    void browseRequested();

private:
    void rebuild();
    void showFailure(const QString& reason);
    [[nodiscard]] QWidget* buildCards(const QList<core::CatalogEntry>& entries);
    /// The card's foot, for where its download stands.
    void refreshCard(const QString& dictId);
    [[nodiscard]] QWidget* buildFoot(const core::CatalogEntry& entry, const services::DownloadStatus* status);
    [[nodiscard]] QPushButton* downloadButton(const core::CatalogEntry& entry, const QString& text,
                                              const QString& icon, const QString& tip);
    void showProgress(tk::ui::ProgressLine* line, const services::DownloadStatus& status) const;

    struct Card
    {
        core::CatalogEntry entry;
        QWidget* foot = nullptr; ///< Download, the progress, or what went wrong
        QVBoxLayout* column = nullptr;
    };

    services::DictionaryManager& m_manager;
    DownloadPace* m_pace;
    StatePane* m_pane;
    QHash<QString, Card> m_cards;
};

} // namespace omnidict::ui
