// SPDX-License-Identifier: MIT
#include "tk/ui/overlays.h"

#include "paint.h"
#include "tk/ui/icons.h"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QtMath>
#include <QTextLayout>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWidgetAction>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kToastMs = 4000;
constexpr int kToastWithActionMs = 8000;
constexpr int kToastSlideMs = 160;
constexpr int kToastRise = 8;

class ShadowHost : public QWidget
{
public:
    ShadowHost(QWidget* part, qreal corner, QWidget* parent)
        : QWidget(parent)
        , m_part(part)
        , m_corner(corner)
    {
        setObjectName(u"shadowHost"_s);
        // The shadow's room is in plain pixels, whatever the text size.
        setProperty("kFixed", true);
        auto* box = new QVBoxLayout(this);
        box->setContentsMargins(shadowMargins());
        part->setParent(this);
        box->addWidget(part);
    }

    [[nodiscard]] QWidget* part() const { return m_part; }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        paintShadow(&p, QRectF(m_part->geometry()), m_corner);
    }

private:
    QWidget* m_part;
    qreal m_corner;
};

// Carries a toast at the bottom centre of its window until it has been read.
class ToastHost : public ShadowHost
{
public:
    ToastHost(Toast* toast, QWidget* window)
        : ShadowHost(toast, radius::card(), window)
        , m_toast(toast)
        , m_timer(new QTimer(this))
    {
        setObjectName(u"toastHost"_s);
        window->installEventFilter(this);
        m_timer->setSingleShot(true);
        connect(m_timer, &QTimer::timeout, this, [this] {
            if (underMouse() || isAncestorOf(QApplication::focusWidget())) {
                m_timer->start(1000);
                return;
            }
            deleteLater();
        });
        m_timer->start(toast->actionButton() != nullptr ? kToastWithActionMs : kToastMs);
        connect(toast, &Toast::dismissed, this, &QObject::deleteLater);
        connect(toast, &Toast::actionTriggered, this, &QObject::deleteLater);
        auto* reach = new QShortcut(QKeySequence(Qt::Key_F6), this);
        reach->setContext(Qt::WindowShortcut);
        connect(reach, &QShortcut::activated, toast, [toast] {
            QWidget* target = toast->actionButton() != nullptr ? static_cast<QWidget*>(toast->actionButton())
                                                               : toast->dismissButton();
            target->setFocus(Qt::ShortcutFocusReason);
        });
        place(0);
        show();
        raise();
        if (const int ms = duration(kToastSlideMs); ms > 0) {
            auto* slide = new QVariantAnimation(this);
            slide->setDuration(ms);
            slide->setStartValue(kToastRise);
            slide->setEndValue(0);
            slide->setEasingCurve(QEasingCurve::OutCubic);
            connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { place(v.toInt()); });
            slide->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize) {
            place(0);
        }
        return false;
    }

private:
    void place(int lower)
    {
        const QWidget* window = parentWidget();
        const QMargins shadow = shadowMargins();
        const int sides = shadow.left() + shadow.right();
        const int widest = window->width() - (2 * pad::page()) + sides;
        const int width = std::min(m_toast->sizeHint().width() + sides, widest);
        const int height = layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(width) : sizeHint().height();
        setGeometry((window->width() - width) / 2, window->height() - pad::page() - height + shadow.bottom() + lower,
                    width, height);
    }

    Toast* m_toast;
    QTimer* m_timer;
};

} // namespace

// ---- Toast ----

Toast::Toast(const QString& text, const QString& action, State state, QWidget* parent)
    : QFrame(parent)
    , m_text(text)
    , m_dismiss(iconButton(u"x"_s, tr("Dismiss"), {}, Kind::Flat, Size::Small, this))
{
    setObjectName(u"toast"_s);
    setAccessibleName(text);
    const bool failed = state == State::Error;
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(scaled(16), pad::list(), pad::list(), pad::list());
    row->setSpacing(gap::items());
    const int line = size::controlSmall();
    auto* icon = new Icon(failed ? u"circle-alert"_s : u"circle-check"_s, failed ? Tone::Danger : Tone::Success,
                          size::icon(), this);
    icon->setLineHeight(line);
    row->addWidget(icon, 0, Qt::AlignTop);
    auto* words = label(text, Role::Body, Tone::Text, this);
    words->setObjectName(u"toastText"_s);
    words->setWordWrap(true);
    // The words stand in the middle of a small control's height, so they line up with the buttons.
    const auto centre = [words] {
        const int lift = std::max(0, (size::controlSmall() - words->fontMetrics().height()) / 2);
        words->setContentsMargins(0, lift, 0, lift);
    };
    centre();
    connect(notifier(), &StyleNotifier::scaleChanged, words, centre, Qt::QueuedConnection);
    words->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    words->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    row->addWidget(words, 1);
    if (!action.isEmpty()) {
        m_action = button(action, Kind::Link, Size::Default, {}, this);
        setRole(m_action, Role::BodyStrong);
        m_action->setMinimumHeight(line);
        row->addWidget(m_action, 0, Qt::AlignTop);
        connect(m_action, &QPushButton::clicked, this, &Toast::actionTriggered);
    }
    row->addWidget(m_dismiss, 0, Qt::AlignTop);
    connect(m_dismiss, &QToolButton::clicked, this, &Toast::dismissed);
}

Toast::~Toast() = default;

QSize Toast::sizeHint() const
{
    const QLabel* words = findChild<QLabel*>(u"toastText"_s, Qt::FindDirectChildrenOnly);
    const QMargins edge = layout()->contentsMargins();
    int others = edge.left() + edge.right() + size::icon() + m_dismiss->sizeHint().width() + (2 * layout()->spacing());
    if (m_action != nullptr) {
        others += m_action->sizeHint().width() + layout()->spacing();
    }
    const int widest = scaled(520);
    const int text = std::min(words->fontMetrics().horizontalAdvance(m_text) + 2, std::max(widest - others, scaled(120)));
    const int width = others + text;
    return {width, layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(width) : layout()->sizeHint().height()};
}

void Toast::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    const QRectF box(rect());
    paint::fillRounded(&p, box, radius::card(), t.elevated);
    paint::strokeRounded(&p, box, radius::card(), t.border, 1.0);
}

Toast* showToast(QWidget* window, const QString& text, const QString& action, std::function<void()> onAction,
                 State state)
{
    const auto old = window->findChildren<QWidget*>(u"toastHost"_s, Qt::FindDirectChildrenOnly);
    for (QWidget* host : old) {
        host->hide();
        host->deleteLater();
    }
    auto* toast = new Toast(text, action, state);
    if (onAction) {
        QObject::connect(toast, &Toast::actionTriggered, toast, [run = std::move(onAction)] { run(); });
    }
    auto* host = new ToastHost(toast, window);
    if (toast->actionButton() != nullptr && action == QCoreApplication::translate("tk::ui", "Undo")) {
        auto* undo = new QShortcut(QKeySequence::Undo, host);
        QObject::connect(undo, &QShortcut::activated, toast->actionButton(), &QPushButton::click);
    }
    QAccessibleAnnouncementEvent announcement(toast, text);
    QAccessible::updateAccessibility(&announcement);
    return toast;
}

// ---- menus ----

void popUnder(QMenu* menu, QWidget* button)
{
    menu->ensurePolished();
    // The menu's own box, without the room its shadow takes around it.
    const QMargins shadow = menu->contentsMargins();
    const int width = menu->sizeHint().width() - shadow.left() - shadow.right();
    const bool rtl = button->layoutDirection() == Qt::RightToLeft;
    menu->popup(button->mapToGlobal(QPoint(rtl ? 0 : button->width() - width, button->height() + 2)));
    // The menu knows its width only once shown: line its box up with the button's edge.
    const QRect box = menu->geometry().marginsRemoved(menu->contentsMargins());
    const int edge = button->mapToGlobal(QPoint(rtl ? 0 : button->width() - 1, 0)).x();
    const int shift = rtl ? edge - box.left() : edge - box.right();
    QPoint at = menu->pos() + QPoint(shift, 0);
    // Kept on the button's screen: at a screen's edge it must not spill onto the next one.
    if (const QScreen* screen = button->screen()) {
        const QRect room = screen->availableGeometry();
        at.setX(std::clamp(at.x(), room.left() - shadow.left(), std::max(room.left() - shadow.left(), room.right() + 1 + shadow.right() - menu->width())));
    }
    if (at != menu->pos()) {
        menu->move(at);
    }
}

void addMenuHeading(QMenu* menu, const QString& text)
{
    auto* heading = label(text, Role::Label, Tone::Muted, menu);
    heading->setObjectName(u"menuHeading"_s);
    heading->setContentsMargins(gap::small() + pad::row(), scaled(8), pad::row(), scaled(4));
    auto* item = new QWidgetAction(menu);
    item->setDefaultWidget(heading);
    item->setEnabled(false);
    menu->addAction(item);
}

QAction* addMenuItem(QMenu* menu, const QString& icon, const QString& text, const QKeySequence& key)
{
    QAction* item = menu->addAction(icons::themed(icon, Tone::Muted), text);
    item->setShortcut(key);
    item->setShortcutVisibleInContextMenu(true);
    return item;
}

QAction* addDangerItem(QMenu* menu, const QString& icon, const QString& text, const QKeySequence& key)
{
    QAction* item = menu->addAction(icons::themed(icon, Tone::Danger), text);
    item->setShortcut(key);
    item->setShortcutVisibleInContextMenu(true);
    item->setProperty("danger", true);
    return item;
}

void setProMark(QAction* action, bool shown)
{
    action->setProperty("pro", shown);
    Q_EMIT action->changed();
}

// ---- specimens ----

namespace {

class TipSpecimen : public QWidget
{
public:
    TipSpecimen(QString text, QString key, QWidget* parent)
        : QWidget(parent)
        , m_text(std::move(text))
        , m_key(std::move(key))
    {
        setObjectName(u"tipSpecimen"_s);
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        setAccessibleName(m_text);
    }

    [[nodiscard]] QSize sizeHint() const override { return boxFor(scaled(320)); }
    [[nodiscard]] QSize minimumSizeHint() const override
    {
        return {std::min(sizeHint().width(), scaled(120)), QFontMetrics(ui::font(Role::Small)).height() + (2 * padY())};
    }
    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override { return boxFor(width).height(); }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        const QRectF box(QPointF(0, 0), QSizeF(boxFor(width())));
        paint::fillRounded(&p, box, radius::control, t.elevated);
        paint::strokeRounded(&p, box, radius::control, t.border, 1.0);
        p.setFont(ui::font(Role::Small));
        p.setPen(t.text);
        const int keyWidth = keyRoom();
        const QRectF words = box.adjusted(padX(), padY(), -padX() - keyWidth, -padY());
        QTextOption wrap(Qt::AlignLeft | Qt::AlignVCenter);
        wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        p.drawText(words, m_text, wrap);
        if (!m_key.isEmpty()) {
            p.setPen(t.muted);
            p.drawText(QRectF(words.right() + gap::related(), words.top(), keyWidth, words.height()),
                       static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter), m_key);
        }
    }

private:
    [[nodiscard]] static int padX() { return scaled(10); }
    [[nodiscard]] static int padY() { return scaled(5); }
    [[nodiscard]] int keyRoom() const
    {
        return m_key.isEmpty() ? 0 : gap::related() + QFontMetrics(ui::font(Role::Small)).horizontalAdvance(m_key) + 1;
    }

    // The box the tip takes when it may be `room` px wide at most.
    [[nodiscard]] QSize boxFor(int room) const
    {
        const QFontMetrics fm(ui::font(Role::Small));
        const int widest = std::min(room, scaled(320)) - (2 * padX()) - keyRoom();
        const int oneLine = fm.horizontalAdvance(m_text) + 2;
        if (oneLine <= widest) {
            return {oneLine + keyRoom() + (2 * padX()), fm.height() + (2 * padY())};
        }
        QTextOption wrap;
        wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        QTextLayout text(m_text, ui::font(Role::Small));
        text.setTextOption(wrap);
        text.beginLayout();
        qreal height = 0;
        for (QTextLine line = text.createLine(); line.isValid(); line = text.createLine()) {
            line.setLineWidth(std::max(widest, 1));
            height += line.height();
        }
        text.endLayout();
        return {std::max(widest, 1) + keyRoom() + (2 * padX()), qCeil(height) + (2 * padY())};
    }

    QString m_text;
    QString m_key;
};

} // namespace

QWidget* tipSpecimen(const QString& text, const QString& key, QWidget* parent)
{
    return new TipSpecimen(text, key, parent);
}

QWidget* withShadow(QWidget* part, qreal corner, QWidget* parent)
{
    return new ShadowHost(part, corner, parent);
}

} // namespace tk::ui
