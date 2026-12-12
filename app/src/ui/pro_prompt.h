#pragma once

#include "services/pro_status.h"
#include "tk/ui/overlays.h"

#include <QString>

class QLabel;

namespace omnidict::ui {

/// Search more than one dictionary with Pro (mocks/pro-prompts.html): asked on Free when a second
/// dictionary is switched on, or All dictionaries is picked in the filter. The free way on is at
/// the left ("Use English instead"), then Cancel and Choose a plan. Cancel changes nothing. A
/// purchase that arrives while it is open closes it with nowPro().
class DictionaryProPrompt : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DictionaryProPrompt)

public:
    /// `onName` is the dictionary that is on; `newName` the one asked for, empty for all of them.
    DictionaryProPrompt(services::ProStatus& pro, const QString& onName, const QString& newName,
                        QWidget* parent = nullptr);
    ~DictionaryProPrompt() override;

Q_SIGNALS:
    void swapChosen();
    void whatProAddsRequested();
    void nowPro();

private:
    void refreshNote();

    services::ProStatus& m_pro;
    QLabel* m_note;
};

} // namespace omnidict::ui
