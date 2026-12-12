#include "ui/report_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"

#include <QDesktopServices>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kWidth = 660;
constexpr int kAllButtonsWidth = 620;
constexpr int kMaxTitleLength = 80;
constexpr int kMaxBodyLength = 5000; // the page refuses longer addresses
const QString kIssuePage = u"https://github.com/keshavbhatt/omnidict/issues/new"_s;
const QString kSupportMail = u"mailto:connect@ktechpit.com"_s;

/// What was typed and not sent yet, kept until the app quits (mocks/bug-report.html note 2).
QString& draft()
{
    static QString text;
    return text;
}

QString titleOf(const QString& said)
{
    const QString line = said.trimmed().section(u'\n', 0, 0).trimmed();
    return line.size() > kMaxTitleLength ? line.left(kMaxTitleLength).trimmed() + u"..."_s : line;
}

QUrl filled(const QString& address, const QString& titleKey, const QString& said, const QString& details)
{
    QString body = said.trimmed().left(kMaxBodyLength - details.size());
    body = body.isEmpty() ? details : body + u"\n\n"_s + details;
    // Encoded by hand: QUrlQuery leaves "+" as it is, which a form reads as a space.
    const auto encoded = [](const QString& text) {
        return QString::fromLatin1(QUrl::toPercentEncoding(text));
    };
    QUrlQuery query;
    query.addQueryItem(titleKey, encoded(titleOf(said)));
    query.addQueryItem(u"body"_s, encoded(body));
    QUrl url(address);
    url.setQuery(query);
    return url;
}

} // namespace

ReportSheet::ReportSheet(const QString& details, QWidget* parent)
    : tk::ui::ReportSheet({.details = details.split(u'\n', Qt::SkipEmptyParts),
                           .leftOut = tr("nothing from your lookups or favourites")},
                          parent)
    , m_details(details)
    , m_mail(
          tk::ui::button(tr("Send by email"), tk::ui::Kind::Default, tk::ui::Size::Default, u"send"_s, this))
{
    setObjectName(u"reportSheet"_s);
    setWidthPx(kWidth);
    textArea()->setPlainText(draft());
    connect(textArea(), &QPlainTextEdit::textChanged, this, [this] { draft() = textArea()->toPlainText(); });

    m_mail->setObjectName(u"sendByEmail"_s);
    m_mail->setAccessibleName(tr("Send by email"));
    m_mail->setToolTip(tr("Send by email: opens your mail app with the report in it"));
    connect(m_mail, &QPushButton::clicked, this, [this] {
        send(mailUrl(textArea()->toPlainText(), m_details), tr("The report opened in your mail app"));
    });
    addFootLead(m_mail);
    connect(this, &tk::ui::ReportSheet::openPageRequested, this, [this] {
        send(issueUrl(textArea()->toPlainText(), m_details), tr("The report page opened in your browser"));
    });
}

ReportSheet::~ReportSheet() = default;

void ReportSheet::resizeEvent(QResizeEvent* event)
{
    tk::ui::ReportSheet::resizeEvent(event);
    // Four buttons do not fit in a narrow window: this one keeps its icon alone.
    m_mail->setText(width() < tk::ui::scaled(kAllButtonsWidth) ? QString() : tr("Send by email"));
}

QUrl ReportSheet::issueUrl(const QString& said, const QString& details)
{
    return filled(kIssuePage, u"title"_s, said, details);
}

QUrl ReportSheet::mailUrl(const QString& said, const QString& details)
{
    return filled(kSupportMail, u"subject"_s, said, details);
}

void ReportSheet::send(const QUrl& url, const QString& toast)
{
    QWidget* over = window();
    if (!QDesktopServices::openUrl(url)) {
        setFootLine(tk::ui::State::Error,
                    tr("Nothing opened. Copy details and write to connect@ktechpit.com."));
        return;
    }
    finish(true);
    tk::ui::showToast(over, toast);
}

} // namespace omnidict::ui
