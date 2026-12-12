#pragma once

#include <QWidget>

class QHBoxLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QTimer;
class QToolButton;

namespace omnidict::ui {

/// The bar at the top of the window (mocks/main.html): the app's mark at the left, the search
/// with the dictionary filter in the middle, Dictionaries and the main menu at the right. When
/// room is short the name folds away first, then the search gives way; the filter always names
/// its dictionary.
class MainBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MainBar)

public:
    explicit MainBar(QWidget* parent = nullptr);
    ~MainBar() override;

    [[nodiscard]] QLineEdit* search() const { return m_search; }
    [[nodiscard]] QMenu* filterMenu() const { return m_filterMenu; }
    [[nodiscard]] QMenu* mainMenu() const { return m_mainMenu; }
    /// The dictionary searched, named on the filter button.
    void setFilterName(const QString& name);
    /// While `count` dictionaries download the Dictionaries button turns a ring and says so.
    void setDownloads(int count);
    /// Nothing to search: the field and the filter are off.
    void setSearchable(bool searchable);
    void openFilterMenu();
    void openMainMenu();

    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    void dictionariesRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void fit();
    void nameFilter(int room);

    QWidget* m_brand;
    QLabel* m_brandName;
    QWidget* m_find;
    QLineEdit* m_search;
    QPushButton* m_filter;
    QMenu* m_filterMenu;
    QWidget* m_end;
    QToolButton* m_dictionaries;
    QTimer* m_ring; ///< turns the Dictionaries button's ring
    QToolButton* m_menu;
    QMenu* m_mainMenu;
    QString m_filterName;
};

} // namespace omnidict::ui
