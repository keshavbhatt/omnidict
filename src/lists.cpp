// SPDX-License-Identifier: MIT
#include "tk/ui/lists.h"

#include "paint.h"
#include "tk/ui/icons.h"
#include "tk/ui/progress.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

// The tile or thumbnail before a row's text.
class Tile : public QWidget
{
public:
    Tile(QString content, bool thumb, QWidget* parent)
        : QWidget(parent)
        , m_content(std::move(content))
        , m_thumb(thumb)
    {
        setFixedSize(scaled(36), scaled(thumb ? 44 : 36));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    Tile(QIcon picture, QWidget* parent)
        : QWidget(parent)
        , m_picture(std::move(picture))
        , m_thumb(false)
    {
        setFixedSize(scaled(36), scaled(36));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        if (!m_picture.isNull()) {
            // The picture is the whole tile, as it is: no fill behind it, faint when unusable.
            m_picture.paint(&p, rect(), Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
            return;
        }
        paint::fillRounded(&p, QRectF(rect()), m_thumb ? radius::xs : radius::control, m_thumb ? t.sunk : t.fill);
        const QColor fore = isEnabled() ? t.muted : t.faint;
        if (icons::exists(m_content)) {
            const int side = size::icon();
            p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                         icons::pixmap(m_content, fore, side, devicePixelRatioF()));
        } else {
            p.setFont(ui::font(Role::Label));
            p.setPen(fore);
            p.drawText(rect(), Qt::AlignCenter, m_content);
        }
    }

private:
    QString m_content;
    QIcon m_picture;
    bool m_thumb;
};

} // namespace

ListRow::ListRow(const QString& title, QWidget* parent)
    : QFrame(parent)
    , m_row(new QHBoxLayout(this))
    , m_text(new QVBoxLayout)
    , m_actions(new QHBoxLayout)
    , m_title(new ElidedLabel(title, this))
    , m_ring(new BusyRing(false, this))
    , m_meta(new NumberLabel({}, Role::Small, this))
    , m_amount(new NumberLabel({}, Role::Body, this))
{
    setObjectName(u"listRow"_s);
    setMinimumHeight(size::row());
    m_row->setContentsMargins(pad::row(), scaled(8), pad::row(), scaled(8));
    m_row->setSpacing(gap::items());
    m_text->setSpacing(gap::tight());
    m_text->setContentsMargins(0, 0, 0, 0);
    m_actions->setSpacing(gap::small());
    m_actions->setContentsMargins(0, 0, 0, 0);
    setRole(m_title, Role::Body);
    m_title->setObjectName(u"rowTitle"_s);
    m_title->setMinimumWidth(m_title->fontMetrics().horizontalAdvance(u"mmmmm"_s));
    m_text->addWidget(m_title);
    m_row->addLayout(m_text, 1);
    setTone(m_meta, Tone::Muted);
    m_meta->setObjectName(u"rowMeta"_s);
    m_amount->setObjectName(u"rowAmount"_s);
    m_ring->hide();
    m_meta->hide();
    m_amount->hide();
    m_row->addWidget(m_ring);
    m_row->addWidget(m_meta);
    m_row->addWidget(m_amount);
    m_row->addLayout(m_actions);
    setAccessibleName(title);
}

ListRow::~ListRow() = default;

void ListRow::setTitle(const QString& title)
{
    m_title->setText(title);
    setAccessibleName(title);
}

QString ListRow::title() const
{
    return m_title->text();
}

void ListRow::setFileName(bool fileName)
{
    m_title->setElideMode(fileName ? Qt::ElideMiddle : Qt::ElideRight);
}

void ListRow::setLead(QWidget* lead)
{
    delete m_lead;
    m_lead = lead;
    m_row->insertWidget(m_grip != nullptr ? 1 : 0, lead, 0, Qt::AlignVCenter);
    restyle();
}

void ListRow::setLeadingIcon(const QString& icon)
{
    setLead(new Icon(icon, Tone::Muted, size::icon(), this));
}

void ListRow::setTile(const QString& iconOrLetters)
{
    setLead(new Tile(iconOrLetters, false, this));
}

void ListRow::setPicture(const QIcon& picture)
{
    setLead(new Tile(picture, this));
}

void ListRow::setThumb(const QString& icon)
{
    setLead(new Tile(icon, true, this));
}

void ListRow::setNote(const QString& note, State state, bool wraps)
{
    m_idleNote = note;
    m_noteState = state;
    m_noteWraps = wraps;
    // Words that change often, such as a download's progress, keep their label: a new one would
    // flash in before the layout places it, and the rows under it would jump.
    if (m_note != nullptr && !note.isEmpty() && (qobject_cast<ElidedLabel*>(m_note) == nullptr) == wraps) {
        if (m_note->text() != note) {
            m_note->setText(note);
        }
        setTone(m_note, stateTone(state));
        setAccessibleDescription(note);
        restyle();
        return;
    }
    delete m_note;
    m_note = nullptr;
    if (!note.isEmpty()) {
        if (wraps) {
            m_note = new QLabel(note, this);
            m_note->setWordWrap(true);
        } else {
            m_note = new ElidedLabel(note, this);
        }
        m_note->setObjectName(u"rowNote"_s);
        setRole(m_note, Role::Small);
        setTone(m_note, stateTone(state));
        m_text->addWidget(m_note);
        setAccessibleDescription(note);
    }
    restyle();
}

void ListRow::setMeta(const QString& meta)
{
    m_meta->setText(meta);
    m_meta->setVisible(!meta.isEmpty());
}

void ListRow::setAmount(const QString& amount)
{
    m_amount->setText(amount);
    m_amount->setVisible(!amount.isEmpty());
}

void ListRow::setBadge(const QString& text, BadgeKind kind)
{
    if (m_badge == nullptr) {
        m_badge = new Badge(text, kind, this);
        m_row->insertWidget(m_row->indexOf(m_amount) + 1, m_badge);
    }
    m_badge->setText(text);
    m_badge->setKind(kind);
    m_badge->setVisible(!text.isEmpty());
}

void ListRow::addAction(QWidget* action)
{
    action->setParent(this);
    m_actions->addWidget(action);
}

void ListRow::setGrip(bool grip)
{
    if (grip && m_grip == nullptr) {
        auto* handle = new Icon(u"grip-vertical"_s, Tone::Faint, size::icon(), this);
        handle->setAttribute(Qt::WA_TransparentForMouseEvents, false);
        handle->setObjectName(u"rowGrip"_s);
        handle->setCursor(Qt::OpenHandCursor);
        handle->setToolTip(tr("Drag to reorder"));
        m_grip = handle;
        m_row->insertWidget(0, handle);
    } else if (!grip) {
        delete m_grip;
        m_grip = nullptr;
    }
}

QWidget* ListRow::gripHandle() const
{
    return m_grip;
}

void ListRow::setSelected(bool selected)
{
    m_selected = selected;
    restyle();
}

void ListRow::setBusy(const QString& words)
{
    const bool busy = !words.isEmpty();
    m_ring->setVisible(busy);
    const QString idle = m_idleNote;
    const State state = m_noteState;
    const bool wraps = m_noteWraps;
    if (busy) {
        setNote(words, State::Note, false);
        m_idleNote = idle;
        m_noteState = state;
        m_noteWraps = wraps;
    } else {
        setNote(idle, state, wraps);
    }
}

void ListRow::setUnavailable(const QString& reason)
{
    m_unavailable = !reason.isEmpty();
    setMeta(reason);
    restyle();
}

void ListRow::setClickable(bool clickable)
{
    m_clickable = clickable;
    setFocusPolicy(clickable ? Qt::StrongFocus : Qt::NoFocus);
}

void ListRow::setFilled(bool filled)
{
    m_filled = filled;
    update();
}

void ListRow::setFlush(bool flush)
{
    m_flush = flush;
    const int side = flush ? 0 : pad::row();
    const QMargins was = m_row->contentsMargins();
    m_row->setContentsMargins(side, was.top(), side, was.bottom());
    update();
}

void ListRow::restyle()
{
    const bool strong = m_selected || m_note != nullptr;
    setRole(m_title, strong ? Role::BodyStrong : Role::Body);
    setTone(m_title, m_unavailable ? Tone::Faint : Tone::Text);
    if (auto* icon = qobject_cast<Icon*>(m_lead)) {
        icon->setTone(m_unavailable ? Tone::Faint : m_selected ? Tone::Accent : Tone::Muted);
    } else if (m_lead != nullptr) {
        m_lead->setEnabled(!m_unavailable);
    }
    update();
}

void ListRow::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    const QString frozen = paint::forced(this);
    QPainter p(this);
    if (m_filled) {
        paint::fillRounded(&p, QRectF(rect()), radius::control, t.fill);
    }
    QColor back(Qt::transparent);
    if (m_selected) {
        back = t.accentSoft;
    } else if (m_unavailable) {
        back = Qt::transparent;
    } else if ((m_pressed && m_clickable) || frozen == u"pressed") {
        back = t.pressed;
    } else if ((m_hover && !m_flush) || frozen == u"hover") {
        back = t.hover;
    }
    paint::fillRounded(&p, QRectF(rect()), radius::control, back);
}

void ListRow::enterEvent(QEnterEvent* event)
{
    QFrame::enterEvent(event);
    m_hover = true;
    update();
}

void ListRow::leaveEvent(QEvent* event)
{
    QFrame::leaveEvent(event);
    m_hover = false;
    m_pressed = false;
    update();
}

void ListRow::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_clickable && !m_unavailable) {
        m_pressed = true;
        update();
    }
}

void ListRow::mouseReleaseEvent(QMouseEvent* event)
{
    const bool was = m_pressed;
    m_pressed = false;
    update();
    if (was && rect().contains(event->pos())) {
        Q_EMIT clicked();
    }
}

void ListRow::keyPressEvent(QKeyEvent* event)
{
    const bool acts = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space;
    if (acts && m_clickable && !m_unavailable) {
        Q_EMIT clicked();
        return;
    }
    QFrame::keyPressEvent(event);
}

DetailList::DetailList(QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
{
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(0);
}

DetailList::~DetailList() = default;

int DetailList::addRow(const QString& name, const QString& value)
{
    m_column->addWidget(hairline(this));
    auto* line = new QWidget(this);
    auto* row = new QHBoxLayout(line);
    row->setContentsMargins(0, scaled(5), 0, scaled(5));
    row->setSpacing(gap::items());
    QLabel* key = label(name, Role::Small, Tone::Muted, line);
    key->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    row->addWidget(key);
    auto* shown = new ElidedLabel(value, line);
    setRole(shown, Role::Small);
    shown->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    shown->setAccessibleName(name);
    row->addWidget(shown, 1);
    m_column->addWidget(line);
    m_values << shown;
    return static_cast<int>(m_values.size()) - 1;
}

void DetailList::setValue(int row, const QString& value)
{
    if (row >= 0 && row < m_values.size()) {
        m_values.at(row)->setText(value);
    }
}

QString DetailList::value(int row) const
{
    return row >= 0 && row < m_values.size() ? m_values.at(row)->text() : QString();
}

void DetailList::clear()
{
    while (QLayoutItem* item = m_column->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    m_values.clear();
}

QVBoxLayout* listColumn(QWidget* parent)
{
    auto* column = new QVBoxLayout(parent);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::tight());
    return column;
}

} // namespace tk::ui
