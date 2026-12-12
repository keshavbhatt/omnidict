#pragma once

#include "tk/ui/shared.h"

#include <QString>
#include <QUrl>

class QPushButton;

namespace omnidict::ui {

/// Report a problem (mocks/bug-report.html): what happened in the person's words, and the
/// details that go with it, always in sight. The report page opens filled in, details included;
/// Send by email does the same in the mail app. What was typed stays until the app quits, so a
/// sheet closed by mistake loses nothing.
class ReportSheet : public tk::ui::ReportSheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ReportSheet)

public:
    /// `details`: diagnosticsText().
    explicit ReportSheet(const QString& details, QWidget* parent = nullptr);
    ~ReportSheet() override;

    /// The new-issue page with the report filled in; its first line becomes the title.
    [[nodiscard]] static QUrl issueUrl(const QString& said, const QString& details);
    [[nodiscard]] static QUrl mailUrl(const QString& said, const QString& details);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    /// Opens `url`, says so and closes the sheet; what was typed stays, in case nothing was sent.
    void send(const QUrl& url, const QString& toast);

    QString m_details;
    QPushButton* m_mail;
};

} // namespace omnidict::ui
