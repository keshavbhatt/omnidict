#pragma once

#include "services/pro_status.h"
#include "tk/ui/overlays.h"

namespace omnidict::ui {

/// What Pro adds (mocks/pro-compare.html), Microsoft Store build only: Free and Pro side by side.
/// Choose a plan opens the checkout with `source`, where the sheet was asked for.
class WhatProAddsSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(WhatProAddsSheet)

public:
    WhatProAddsSheet(services::ProStatus& pro, services::ProStatus::Source source, QWidget* parent = nullptr);
    ~WhatProAddsSheet() override;

private:
    QWidget* buildTable();
};

} // namespace omnidict::ui
