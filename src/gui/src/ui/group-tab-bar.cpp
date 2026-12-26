#include "ui/group-tab-bar.h"
#include <QFontMetricsF>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionTab>
#include <QToolButton>
#include <QtMath>
#include "ui/tab-group-manager.h"


// Space around the chip of a group header
#define CHIP_MARGIN 5
// Space between the chip borders and its content
#define CHIP_PADDING 8
// Maximum width of the group name before it gets elided
#define CHIP_MAX_TEXT_WIDTH 160
// Size of the chip of an unnamed group
#define CHIP_DOT_SIZE 12
// Thickness of the line under the tabs of a group
#define GROUP_LINE_WIDTH 2


GroupTabBar::GroupTabBar(QWidget *parent)
	: QTabBar(parent)
{
	setAttribute(Qt::WA_Hover, true);
	connect(this, &QTabBar::tabMoved, this, &GroupTabBar::trackMovedTab);
}

void GroupTabBar::setGroupManager(TabGroupManager *manager)
{
	m_groups = manager;
	update();
}


bool GroupTabBar::isVertical() const
{
	const QTabBar::Shape s = shape();
	return s == RoundedWest || s == RoundedEast || s == TriangularWest || s == TriangularEast;
}

QFont GroupTabBar::chipFont() const
{
	QFont f = font();
	f.setWeight(QFont::DemiBold);
	return f;
}

QSize GroupTabBar::chipSize(const TabGroup *group) const
{
	const QFontMetrics fm(chipFont());
	const int height = fm.height() + 4;

	// Vertical tab bars only show a colored dot
	if (isVertical()) {
		return { CHIP_DOT_SIZE, CHIP_DOT_SIZE };
	}

	int contentWidth = 0;
	if (!group->name.isEmpty()) {
		// Use the exact text width, to prevent the name from being elided because of rounding
		const int textWidth = qCeil(QFontMetricsF(chipFont()).horizontalAdvance(group->name)) + 1;
		contentWidth += qMin(textWidth, CHIP_MAX_TEXT_WIDTH);
	}
	if (group->collapsed) {
		const int badgeHeight = height - 6;
		const int badgeWidth = qMax(badgeHeight, fm.horizontalAdvance(QString::number(group->members.count())) + 8);
		contentWidth += badgeWidth + (contentWidth > 0 ? 6 : 0);
	}

	// Unnamed and expanded groups are shown as a simple dot
	if (contentWidth == 0) {
		return { CHIP_DOT_SIZE, CHIP_DOT_SIZE };
	}

	return { contentWidth + 2 * CHIP_PADDING, height };
}

QRect GroupTabBar::chipRect(int index, const TabGroup *group) const
{
	const QRect rect = tabRect(index);
	const QSize size = chipSize(group);

	// Align the chip with the text of non-selected tabs, which styles usually shift a bit
	int shift = 0;
	if (!isVertical()) {
		shift = (style()->pixelMetric(QStyle::PM_TabBarTabShiftVertical, nullptr, this) + 1) / 2;
		if (shape() == RoundedSouth || shape() == TriangularSouth) {
			shift = -shift;
		}
	}

	return {
		rect.left() + (rect.width() - size.width()) / 2,
		rect.top() + (rect.height() - size.height()) / 2 + shift,
		size.width(),
		size.height()
	};
}


QSize GroupTabBar::tabSizeHint(int index) const
{
	const QSize size = QTabBar::tabSizeHint(index);

	const TabGroup *group = m_groups != nullptr ? m_groups->headerGroupAt(index) : nullptr;
	if (group == nullptr) {
		return size;
	}

	const QSize chip = chipSize(group);
	if (isVertical()) {
		return { size.width(), chip.height() + 2 * CHIP_MARGIN };
	}
	return { chip.width() + 2 * CHIP_MARGIN, size.height() };
}

QSize GroupTabBar::minimumTabSizeHint(int index) const
{
	if (m_groups != nullptr && m_groups->headerGroupAt(index) != nullptr) {
		return tabSizeHint(index);
	}
	return QTabBar::minimumTabSizeHint(index);
}

void GroupTabBar::initStyleOption(QStyleOptionTab *option, int tabIndex) const
{
	QTabBar::initStyleOption(option, tabIndex);

	// Group headers are drawn by us, so we move them out of the way to prevent QTabBar::paintEvent() from drawing them
	if (m_painting && m_groups != nullptr && m_groups->headerGroupAt(tabIndex) != nullptr) {
		option->rect = QRect(-100000, -100000, 1, 1);
	}
}


void GroupTabBar::paintEvent(QPaintEvent *event)
{
	m_painting = true;
	QTabBar::paintEvent(event);
	m_painting = false;

	if (m_groups == nullptr) {
		return;
	}
	const QList<TabGroup*> groups = m_groups->groups();
	if (groups.isEmpty()) {
		return;
	}

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing, true);

	// Don't draw over the scroll buttons
	QRegion clip(rect());
	const QList<QToolButton*> buttons = findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
	for (QToolButton *button : buttons) {
		if (button->isVisible()) {
			clip -= button->geometry();
		}
	}
	painter.setClipRegion(clip);

	for (const TabGroup *group : groups) {
		paintGroup(painter, group);
	}
}

void GroupTabBar::paintGroup(QPainter &painter, const TabGroup *group)
{
	const int headerIndex = m_groups->indexOf(group->header);
	const QRect headerRect = tabRect(headerIndex);
	if (!headerRect.isValid()) {
		return;
	}

	const QRect chip = chipRect(headerIndex, group);
	const QColor color = group->color;
	const QColor textColor = TabGroupManager::textColor(color);
	const bool vertical = isVertical();

	// Line under the tabs of the group
	if (!group->collapsed) {
		QRect span = chip;
		for (QWidget *member : m_groups->members(group)) {
			const QRect r = tabRect(m_groups->indexOf(member));
			if (r.isValid()) {
				span = span.united(r);
			}
		}

		QRect line;
		const QTabBar::Shape s = shape();
		if (s == RoundedSouth || s == TriangularSouth) {
			line = QRect(chip.left(), headerRect.top(), span.right() - chip.left() + 1, GROUP_LINE_WIDTH);
		} else if (s == RoundedWest || s == TriangularWest) {
			line = QRect(headerRect.right() - GROUP_LINE_WIDTH + 1, chip.top(), GROUP_LINE_WIDTH, span.bottom() - chip.top() + 1);
		} else if (s == RoundedEast || s == TriangularEast) {
			line = QRect(headerRect.left(), chip.top(), GROUP_LINE_WIDTH, span.bottom() - chip.top() + 1);
		} else {
			line = QRect(chip.left(), headerRect.bottom() - GROUP_LINE_WIDTH + 1, span.right() - chip.left() + 1, GROUP_LINE_WIDTH);
		}
		painter.fillRect(line, color);
	}

	// Chip background
	QColor background = color;
	if (headerIndex == m_hoveredHeader) {
		background = background.lightness() > 160 ? background.darker(110) : background.lighter(120);
	}
	QPainterPath path;
	path.addRoundedRect(QRectF(chip), chip.height() / 2.0, chip.height() / 2.0);
	painter.fillPath(path, background);

	if (vertical) {
		return;
	}

	// Chip content
	const QFontMetrics fm(chipFont());
	QRect content = chip.adjusted(CHIP_PADDING, 0, -CHIP_PADDING, 0);
	painter.setFont(chipFont());

	if (group->collapsed) {
		const QString count = QString::number(group->members.count());
		const int badgeHeight = chip.height() - 6;
		const int badgeWidth = qMax(badgeHeight, fm.horizontalAdvance(count) + 8);
		const QRect badge(content.right() - badgeWidth + 1, chip.top() + 3, badgeWidth, badgeHeight);

		QColor badgeColor = textColor;
		badgeColor.setAlpha(60);
		QPainterPath badgePath;
		badgePath.addRoundedRect(QRectF(badge), badgeHeight / 2.0, badgeHeight / 2.0);
		painter.fillPath(badgePath, badgeColor);

		painter.setPen(textColor);
		painter.drawText(badge, Qt::AlignCenter, count);

		content.setRight(badge.left() - 7);
	}

	if (!group->name.isEmpty() && content.width() > 0) {
		const QString name = fm.elidedText(group->name, Qt::ElideRight, content.width());
		painter.setPen(textColor);
		painter.drawText(content, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, name);
	}
}


void GroupTabBar::mousePressEvent(QMouseEvent *event)
{
	const int index = tabAt(event->position().toPoint());

	// Clicking on a group header toggles it
	if (m_groups != nullptr && m_groups->headerGroupAt(index) != nullptr) {
		if (event->button() == Qt::LeftButton) {
			emit groupHeaderClicked(index);
			event->accept();
			return;
		}
		QTabBar::mousePressEvent(event);
		return;
	}

	// Keep track of the pressed tab to know where it was dropped if it is dragged
	m_pressedIndex = event->button() == Qt::LeftButton ? index : -1;
	m_pressedTabMoved = false;

	QTabBar::mousePressEvent(event);
}

void GroupTabBar::mouseDoubleClickEvent(QMouseEvent *event)
{
	// Double clicks on a group header count as a second click, so quickly clicking twice toggles it twice
	const int index = tabAt(event->position().toPoint());
	if (m_groups != nullptr && m_groups->headerGroupAt(index) != nullptr) {
		if (event->button() == Qt::LeftButton) {
			emit groupHeaderClicked(index);
		}
		event->accept();
		return;
	}

	QTabBar::mouseDoubleClickEvent(event);
}

void GroupTabBar::mouseReleaseEvent(QMouseEvent *event)
{
	QTabBar::mouseReleaseEvent(event);

	if (event->button() == Qt::LeftButton && m_pressedIndex >= 0) {
		const int index = m_pressedIndex;
		const bool moved = m_pressedTabMoved;
		m_pressedIndex = -1;
		m_pressedTabMoved = false;

		if (moved && index < count()) {
			emit tabDragFinished(index);
		}
	}
}

void GroupTabBar::trackMovedTab(int from, int to)
{
	if (m_pressedIndex < 0) {
		return;
	}

	if (m_pressedIndex == from) {
		m_pressedIndex = to;
	} else if (from < to && m_pressedIndex > from && m_pressedIndex <= to) {
		m_pressedIndex--;
	} else if (from > to && m_pressedIndex >= to && m_pressedIndex < from) {
		m_pressedIndex++;
	}
	m_pressedTabMoved = true;
}

bool GroupTabBar::event(QEvent *event)
{
	switch (event->type()) {
		case QEvent::HoverEnter:
		case QEvent::HoverMove: {
			const auto *hoverEvent = static_cast<QHoverEvent*>(event);
			const int index = tabAt(hoverEvent->position().toPoint());
			const int hovered = m_groups != nullptr && m_groups->headerGroupAt(index) != nullptr ? index : -1;
			if (hovered != m_hoveredHeader) {
				m_hoveredHeader = hovered;
				update();
			}
			break;
		}

		case QEvent::HoverLeave:
		case QEvent::Leave:
			if (m_hoveredHeader != -1) {
				m_hoveredHeader = -1;
				update();
			}
			break;

		default:
			break;
	}

	return QTabBar::event(event);
}
