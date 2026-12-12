// SPDX-License-Identifier: MIT
#include "paint.h"
#include "tk/ui/overlays.h"

#include <QApplication>
#include <QComboBox>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kFadeMs = 140;

// The dimmed layer between the window and its sheet. A click on it closes the sheet, and Tab
// goes round inside the sheet.
class Scrim : public QWidget
{
public:
    Scrim(QWidget* window, Sheet* sheet)
        : QWidget(window)
        , m_sheet(sheet)
    {
        setObjectName(u"sheetScrim"_s);
        setGeometry(window->rect());
        window->installEventFilter(this);
    }

    // Its window is going, the sheet still open: the sheet goes first, while the scrim is whole.
    ~Scrim() override
    {
        if (!m_released) {
            delete m_sheet.data();
        }
    }
    Q_DISABLE_COPY_MOVE(Scrim)

    /// The sheet it dims the window for; null once that sheet has closed.
    [[nodiscard]] Sheet* sheet() const { return m_released ? nullptr : m_sheet.data(); }
    /// The sheet closed: the scrim only waits to be deleted, and no new sheet may take it for an
    /// open one.
    void release()
    {
        m_released = true;
        setObjectName(QString());
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize) {
            setGeometry(parentWidget()->rect());
        }
        return false;
    }

    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.fillRect(rect(), tokens().scrim);
        if (const Sheet* sheet = this->sheet()) {
            paintShadow(&p, QRectF(sheet->geometry()), radius::sheet);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (Sheet* sheet = this->sheet(); sheet != nullptr && !sheet->geometry().contains(event->pos())) {
            sheet->requestClose();
        }
    }

    bool focusNextPrevChild(bool next) override
    {
        Sheet* sheet = this->sheet();
        if (sheet == nullptr) {
            return true;
        }
        QList<QWidget*> stops;
        const auto all = sheet->findChildren<QWidget*>();
        for (QWidget* w : all) {
            if (w->isVisibleTo(sheet) && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus) != 0 &&
                w->focusProxy() == nullptr) {
                stops.append(w);
            }
        }
        if (stops.isEmpty()) {
            return true;
        }
        const qsizetype at = stops.indexOf(QApplication::focusWidget());
        const qsizetype to = at < 0 ? 0 : (at + (next ? 1 : stops.size() - 1)) % stops.size();
        stops.at(to)->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
        return true;
    }

private:
    QPointer<Sheet> m_sheet;
    bool m_released = false;
};

// The body's scroll area. Qt's own keeps the size its content first asked for; a sheet must be
// as tall as its content is now.
class BodyScroll : public QScrollArea
{
public:
    using QScrollArea::QScrollArea;

    [[nodiscard]] QSize sizeHint() const override
    {
        const QWidget* content = widget();
        return content != nullptr ? content->sizeHint() : QScrollArea::sizeHint();
    }
};

// What a sheet holds. In a sheet taller than its window it scrolls at its full height: it is
// never squeezed to the least its parts would bear.
class Content : public QWidget
{
public:
    using QWidget::QWidget;

    [[nodiscard]] QSize minimumSizeHint() const override
    {
        const QLayout* body = layout();
        if (body == nullptr) {
            return QWidget::minimumSizeHint();
        }
        // At the width it is shown at, which its own width is not until it has been laid out.
        const int across = parentWidget() != nullptr ? parentWidget()->width() : width();
        const int height = body->hasHeightForWidth() && across > 0 ? body->totalHeightForWidth(across)
                                                                    : body->totalSizeHint().height();
        return {body->totalMinimumSize().width(), height};
    }
};

// The line beside the buttons, level with their middle while it is one line long.
QWidget* centred(QWidget* line)
{
    auto* cell = new QWidget;
    auto* box = new QVBoxLayout(cell);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    box->addStretch(1);
    box->addWidget(line);
    box->addStretch(1);
    return cell;
}

int widthOf(SheetWidth width)
{
    return width == SheetWidth::Large ? size::sheetLarge() : width == SheetWidth::Medium ? size::sheetMedium()
                                                                                          : size::sheetSmall();
}

} // namespace

FootButtons footButtons(QWidget* parent, const QString& primary, const QList<QWidget*>& leading, bool withCancel,
                        Kind kind)
{
    FootButtons foot{new QHBoxLayout, nullptr, nullptr};
    foot.row->setSpacing(gap::related());
    foot.row->setContentsMargins(0, 0, 0, 0);
    for (qsizetype i = 0; i < leading.size(); ++i) {
        leading.at(i)->setParent(parent);
        foot.row->addWidget(leading.at(i), i == 0 ? 1 : 0);
    }
    if (leading.isEmpty()) {
        foot.row->addStretch(1);
    }
    if (withCancel) {
        foot.cancel = button(QCoreApplication::translate("tk::ui", "Cancel"), Kind::Default, Size::Default, {}, parent);
        foot.cancel->setObjectName(u"footCancel"_s);
        foot.row->addWidget(foot.cancel);
    }
    foot.primary = button(primary, kind, Size::Default, {}, parent);
    foot.primary->setObjectName(u"footPrimary"_s);
    foot.row->addWidget(foot.primary);
    return foot;
}

QToolButton* sheetCloseButton(Sheet* sheet)
{
    QToolButton* close = iconButton(u"x"_s, QCoreApplication::translate("tk::ui", "Close"), {}, Kind::Flat, Size::Default,
                                    sheet);
    close->setObjectName(u"sheetClose"_s);
    close->setToolTip(tipWithKey(QCoreApplication::translate("tk::ui", "Close"), QKeySequence(Qt::Key_Escape)));
    QObject::connect(close, &QToolButton::clicked, sheet, &Sheet::requestClose);
    return close;
}

Sheet::Sheet(const QString& title, QWidget* parent, SheetWidth width)
    : QFrame(parent)
    , m_width(width)
    , m_column(new QVBoxLayout(this))
    , m_titleRow(new QHBoxLayout)
    , m_close(sheetCloseButton(this))
    , m_scroll(new BodyScroll(this))
    , m_content(new Content)
    , m_body(new QVBoxLayout(m_content))
{
    setObjectName(u"sheet"_s);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName(title);
    m_column->setContentsMargins(1, 1, 1, 1);
    m_column->setSpacing(0);
    m_titleRow->setContentsMargins(pad::sheet(), scaled(18), scaled(16), 0);
    m_titleRow->setSpacing(gap::items());
    auto* heading = new ElidedLabel(title, this);
    heading->setObjectName(u"sheetTitle"_s);
    setRole(heading, Role::Heading);
    m_titleRow->addWidget(heading, 1);
    m_titleRow->addWidget(m_close);
    m_column->addLayout(m_titleRow);
    m_body->setContentsMargins(pad::sheet(), gap::groups(), pad::sheet(), pad::sheet());
    m_body->setSpacing(gap::groups());
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setWidget(m_content);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_column->addWidget(m_scroll, 1);
    m_content->installEventFilter(this);
}

Sheet::~Sheet()
{
    // Deleted while open, by its owner rather than by closing: the scrim must not stay behind
    // dimming the window and pointing at a sheet that is gone, and the sheet it stood in for
    // comes back.
    restoreUnder();
    if (m_scrim) {
        auto* scrim = static_cast<Scrim*>(m_scrim.data());
        scrim->release();
        scrim->deleteLater();
    }
}

void Sheet::ensureFoot()
{
    if (m_foot != nullptr) {
        return;
    }
    m_foot = new QWidget(this);
    auto* column = new QVBoxLayout(m_foot);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(hairline(m_foot));
    m_footLine = new StatusLine(State::Note, {}, {}, m_foot);
    m_footLine->setObjectName(u"footLine"_s);
    m_column->addWidget(m_foot);
    m_foot->installEventFilter(this);
}

FootButtons Sheet::setFoot(const QString& primary, Kind kind)
{
    ensureFoot();
    m_destructive = kind == Kind::Destructive;
    FootButtons foot = footButtons(m_foot, primary, {centred(m_footLine)}, true, kind);
    foot.row->setContentsMargins(pad::sheet(), scaled(14), pad::sheet(), scaled(14));
    static_cast<QVBoxLayout*>(m_foot->layout())->addLayout(foot.row);
    m_footRow = foot.row;
    m_primary = foot.primary;
    m_cancel = foot.cancel;
    connect(m_cancel, &QPushButton::clicked, this, [this] { finish(false); });
    setFootLine(State::Note, {});
    return foot;
}

QPushButton* Sheet::setCloseFoot(const QString& note)
{
    ensureFoot();
    FootButtons foot = footButtons(m_foot, QCoreApplication::translate("tk::ui", "Close"), {centred(m_footLine)}, false,
                                   Kind::Default);
    foot.row->setContentsMargins(pad::sheet(), scaled(14), pad::sheet(), scaled(14));
    static_cast<QVBoxLayout*>(m_foot->layout())->addLayout(foot.row);
    m_footRow = foot.row;
    m_cancel = foot.primary;
    m_cancel->setObjectName(u"footClose"_s);
    connect(m_cancel, &QPushButton::clicked, this, [this] { finish(false); });
    setFootLine(State::Note, note);
    m_footLine->setMarkShown(false);
    return m_cancel;
}

void Sheet::reveal(QWidget* part)
{
    if (part == nullptr || !m_content->isAncestorOf(part)) {
        return;
    }
    // After the layout has made room for it: a part shown just now has no place yet.
    QTimer::singleShot(0, this, [scroll = QPointer<QScrollArea>(m_scroll), target = QPointer<QWidget>(part)] {
        QScrollArea* area = scroll.data();
        QWidget* shown = target.data();
        if (area != nullptr && shown != nullptr && shown->isVisible()) {
            area->ensureWidgetVisible(shown, 0, gap::small());
        }
    });
}

void Sheet::addFootLead(QWidget* lead)
{
    ensureFoot();
    Q_ASSERT_X(m_footRow != nullptr, "tk::ui::Sheet::addFootLead", "set the foot first");
    if (m_footRow != nullptr) {
        lead->setParent(m_foot);
        m_footRow->insertWidget(0, lead);
    }
}

void Sheet::setFootLine(State state, const QString& text)
{
    ensureFoot();
    m_footLine->setMarkShown(true);
    m_footLine->setState(state);
    m_footLine->setText(text);
    QSizePolicy policy = m_footLine->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    m_footLine->setSizePolicy(policy);
    m_footLine->setVisible(!text.isEmpty());
    if (m_primary != nullptr) {
        m_primary->setAccessibleDescription(text);
    }
}

void Sheet::setCloseGuard(std::function<bool()> mayClose)
{
    m_mayClose = std::move(mayClose);
}

int Sheet::heightFor(int width) const
{
    const int inner = width - 2;
    const int title = m_titleRow->sizeHint().height();
    const QLayout* body = m_content->layout();
    const int content = body->hasHeightForWidth() ? body->totalHeightForWidth(inner) : body->sizeHint().height();
    const int foot = m_foot != nullptr ? (m_foot->layout()->hasHeightForWidth()
                                              ? m_foot->layout()->totalHeightForWidth(inner)
                                              : m_foot->sizeHint().height())
                                       : 0;
    return title + content + foot + 2;
}

void Sheet::setWidthPx(int px)
{
    m_widthPx = px;
    place();
}

QSize Sheet::sizeHint() const
{
    int width = m_widthPx > 0 ? scaled(m_widthPx) : widthOf(m_width);
    // Never narrower than its content or its foot: a row of buttons in a wide font, or a long way out
    // ("Convert the first file and leave the rest") beside Cancel and the main button, widens the sheet
    // rather than being cut.
    const int foot = m_foot != nullptr ? m_foot->minimumSizeHint().width() : 0;
    const QMargins around = m_column->contentsMargins() + contentsMargins();
    // With room for the scroll bar a low window brings.
    const int content = m_content->layout()->minimumSize().width() + m_scroll->verticalScrollBar()->sizeHint().width();
    const int needed = std::max(foot, content) + around.left() + around.right() + (2 * frameWidth());
    width = std::max(width, needed);
    if (const QWidget* scrim = m_scrim.data(); scrim != nullptr) {
        // In a narrow window it comes closer to the sides, but only as far as it has to.
        const int usual = scrim->width() - (2 * pad::page());
        const int most = scrim->width() - (2 * gap::related());
        width = std::min(width, std::max(usual, std::min(needed, most)));
    }
    return {width, heightFor(width)};
}

QSize Sheet::minimumSizeHint() const
{
    return sizeHint();
}

void Sheet::fitInto(int /*wanted*/, int /*room*/)
{
}

void Sheet::place()
{
    QWidget* scrim = m_scrim.data();
    m_scroll->updateGeometry();
    // The bar is for a sheet taller than its window only: a bar that shows for a moment narrows
    // the text, which then wraps and keeps the bar.
    if (scrim == nullptr) {
        m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        updateGeometry();
        return;
    }
    const int room = scrim->height() - (2 * pad::page());
    fitInto(sizeHint().height(), room);
    QSize s = sizeHint();
    m_scroll->setVerticalScrollBarPolicy(s.height() > room ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    s.setHeight(std::min(s.height(), room));
    setGeometry((scrim->width() - s.width()) / 2, (scrim->height() - s.height()) / 2, s.width(), s.height());
    scrim->update();
}

void Sheet::open(QWidget* window)
{
    const auto open = window->findChildren<QWidget*>(u"sheetScrim"_s, Qt::FindDirectChildrenOnly);
    for (QWidget* other : open) {
        if (Sheet* sheet = static_cast<Scrim*>(other)->sheet()) {
            // One sheet at a time: a stand-in goes together with the sheet it stood in for.
            QPointer<Sheet> below = sheet->under();
            sheet->finish(false);
            if (below) {
                below->finish(false);
            }
        }
    }
    m_opener = QApplication::focusWidget();
    auto* scrim = new Scrim(window, this);
    m_scrim = scrim;
    setParent(scrim);
    scrim->installEventFilter(this);
    place();
    show();
    scrim->show();
    scrim->raise();

    QWidget* first = nullptr;
    if (!m_destructive) {
        const auto inputs = m_content->findChildren<QWidget*>();
        for (QWidget* w : inputs) {
            const bool input = qobject_cast<QLineEdit*>(w) != nullptr || qobject_cast<QPlainTextEdit*>(w) != nullptr ||
                               qobject_cast<QComboBox*>(w) != nullptr;
            if (input && w->isEnabled() && w->isVisibleTo(this)) {
                first = w;
                break;
            }
        }
    }
    if (first == nullptr && !m_destructive) {
        // A search field in the title row, as on Keyboard shortcuts.
        for (int i = 0; i < m_titleRow->count() && first == nullptr; ++i) {
            auto* field = qobject_cast<QLineEdit*>(m_titleRow->itemAt(i)->widget());
            if (field != nullptr && field->isEnabled() && field->isVisibleTo(this)) {
                first = field;
            }
        }
    }
    if (first == nullptr) {
        first = m_cancel != nullptr ? static_cast<QWidget*>(m_cancel) : m_close;
    }
    first->setFocus(Qt::OtherFocusReason);

    if (const int ms = duration(kFadeMs); ms > 0) {
        auto* effect = new QGraphicsOpacityEffect(scrim);
        effect->setOpacity(0.0);
        scrim->setGraphicsEffect(effect);
        auto* fade = new QVariantAnimation(scrim);
        fade->setDuration(ms);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        connect(fade, &QVariantAnimation::valueChanged, effect, [effect](const QVariant& v) { effect->setOpacity(v.toReal()); });
        connect(fade, &QVariantAnimation::finished, scrim, [scrim] { scrim->setGraphicsEffect(nullptr); });
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void Sheet::openOver(Sheet* under)
{
    if (under == nullptr) {
        return;
    }
    QWidget* below = under->m_scrim.data();
    if (below == nullptr) {
        open(under->window());
        return;
    }
    // Read before hiding it, which moves the focus away from the control that asked.
    const QPointer<QWidget> opener = QApplication::focusWidget();
    // Out of sight and out of open()'s way, but kept: it comes back when this one closes.
    below->setObjectName(u"sheetScrimAside"_s);
    below->hide();
    m_under = under;
    open(below->parentWidget());
    m_opener = opener;
}

Sheet* Sheet::under() const
{
    return static_cast<Sheet*>(m_under.data());
}

void Sheet::requestClose()
{
    if (m_mayClose && !m_mayClose()) {
        return;
    }
    finish(false);
}

void Sheet::finish(bool wasAccepted)
{
    QPointer<QWidget> scrim = m_scrim;
    m_scrim = nullptr;
    if (scrim) {
        static_cast<Scrim*>(scrim.data())->release();
        scrim->hide();
    } else {
        hide();
    }
    restoreUnder();
    if (m_opener) {
        m_opener->setFocus(Qt::OtherFocusReason);
    }
    if (wasAccepted) {
        Q_EMIT accepted();
    } else {
        Q_EMIT rejected();
    }
    Q_EMIT closed();
    if (scrim) {
        scrim->deleteLater();
    }
}

// The sheet this one stood in for comes back as it was.
void Sheet::restoreUnder()
{
    auto* under = static_cast<Sheet*>(m_under.data());
    m_under = nullptr;
    if (under != nullptr && under->m_scrim) {
        QWidget* below = under->m_scrim.data();
        below->setObjectName(u"sheetScrim"_s);
        below->show();
        below->raise();
    }
}

// The title row and the foot's buttons are the sheet's own: when their sizes change (a font
// that arrives late, a longer title), the sheet takes its new size.
bool Sheet::event(QEvent* event)
{
    const bool handled = QFrame::event(event);
    if (event->type() == QEvent::LayoutRequest) {
        if (const QSize wanted = sizeHint(); wanted != m_placedFor) {
            m_placedFor = wanted;
            place();
        }
    }
    return handled;
}

bool Sheet::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == m_content || watched == m_foot) && event->type() == QEvent::LayoutRequest) {
        // Before the sizes are read: rows inside nested layouts keep their old ones until then.
        static_cast<QWidget*>(watched)->layout()->activate();
        place();
    } else if (watched == m_scrim && event->type() == QEvent::Resize) {
        place();
    }
    return QFrame::eventFilter(watched, event);
}

void Sheet::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        requestClose();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        // A button with the focus is the one meant, whatever the sheet's own answer is.
        auto* focused = qobject_cast<QAbstractButton*>(QApplication::focusWidget());
        if (focused != nullptr && isAncestorOf(focused) && !focused->isCheckable()) {
            if (!focused->property("busy").toBool()) {
                focused->click();
            }
            return;
        }
        if (m_primary != nullptr && m_primary->isEnabled() && !m_destructive) {
            m_primary->click();
            return;
        }
    }
    QFrame::keyPressEvent(event);
}

void Sheet::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    const QRectF box(rect());
    paint::fillRounded(&p, box, radius::sheet, t.elevated);
    paint::strokeRounded(&p, box, radius::sheet, t.border, 1.0);
}

Sheet* confirmDestructive(QWidget* window, const QString& question, const QString& detail, const QString& action,
                          std::function<void()> onConfirm)
{
    auto* sheet = new Sheet(question, nullptr, SheetWidth::Small);
    sheet->body()->addWidget(new Paragraph(detail, sheet));
    const FootButtons foot = sheet->setFoot(action, Kind::Destructive);
    QObject::connect(foot.primary, &QPushButton::clicked, sheet, [sheet, confirm = std::move(onConfirm)] {
        sheet->finish(true);
        if (confirm) {
            confirm();
        }
    });
    sheet->open(window);
    return sheet;
}

} // namespace tk::ui
