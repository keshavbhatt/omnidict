#include "ui/pro_prompt.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QDesktopServices>
#include <QFontMetrics>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
constexpr int kWidth = 540;
constexpr int kNameWidth = 130;
} // namespace

DictionaryProPrompt::DictionaryProPrompt(services::ProStatus& pro, const QString& onName,
                                         const QString& newName, QWidget* parent)
    : Sheet(tr("Search more than one dictionary with Pro"), parent, tk::ui::SheetWidth::Small)
    , m_pro(pro)
    , m_note(tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, this))
{
    setObjectName(u"dictionaryProPrompt"_s);
    setWidthPx(kWidth);
    auto* text = new tk::ui::Paragraph(
        tr("Free searches one dictionary at a time, and %1 is on. With Pro, every dictionary is searched "
           "at once.")
            .arg(onName),
        this);
    text->setObjectName(u"promptText"_s);
    body()->addWidget(text);
    m_note->setObjectName(u"promptNote"_s);
    m_note->setWordWrap(true);
    m_note->setTextFormat(Qt::RichText);
    m_note->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    connect(m_note, &QLabel::linkActivated, this, [this](const QString& link) {
        if (link == u"#check"_s) {
            m_pro.refresh();
        } else {
            Q_EMIT whatProAddsRequested();
        }
    });
    body()->addWidget(m_note);

    const tk::ui::FootButtons foot = setFoot(tr("Choose a plan"));
    foot.primary->setObjectName(u"promptPlan"_s);
    foot.primary->setProperty("glyph", u"external-link"_s);
    foot.primary->setToolTip(tr("Opens the checkout in your browser, with the prices in your currency"));
    connect(foot.primary, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(m_pro.checkoutUrl(services::ProStatus::Source::Dictionary));
        finish(false);
    });
    if (!newName.isEmpty()) {
        // A long name is cut so the three buttons fit; the tooltip has it whole.
        const QString shown = QFontMetrics(tk::ui::font(tk::ui::Role::BodyStrong))
                                  .elidedText(newName, Qt::ElideRight, tk::ui::scaled(kNameWidth));
        QPushButton* swap = tk::ui::button(tr("Use %1 instead").arg(shown), tk::ui::Kind::Default,
                                           tk::ui::Size::Default, {}, this);
        swap->setObjectName(u"promptSwap"_s);
        swap->setToolTip(tr("Switches %1 off and %2 on").arg(onName, newName));
        connect(swap, &QPushButton::clicked, this, [this] {
            finish(true);
            Q_EMIT swapChosen();
        });
        addFootLead(swap);
    }
    connect(&m_pro, &services::ProStatus::checkingChanged, this, &DictionaryProPrompt::refreshNote);
    connect(&m_pro, &services::ProStatus::statusChanged, this, [this] {
        if (m_pro.hasPro()) {
            finish(true);
            Q_EMIT nowPro();
        }
    });
    refreshNote();
}

DictionaryProPrompt::~DictionaryProPrompt() = default;

void DictionaryProPrompt::refreshNote()
{
    const QString check =
        m_pro.checking() ? tr("Checking with Ktechpit...")
                         : tr("Bought already? %1.").arg(tk::ui::inlineLink(u"#check"_s, tr("Check again")));
    m_note->setText(tr("Every dictionary stays installed either way.") + u' ' +
                    tk::ui::inlineLink(u"#whatpro"_s, tr("What Pro adds")) + u". "_s + check);
}

} // namespace omnidict::ui
