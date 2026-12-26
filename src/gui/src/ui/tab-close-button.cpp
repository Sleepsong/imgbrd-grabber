#include "ui/tab-close-button.h"
#include <QEnterEvent>
#include <QPainter>
#include <QPainterPath>


TabCloseButton::TabCloseButton(QWidget *parent)
	: QAbstractButton(parent)
{
	setFocusPolicy(Qt::NoFocus);
	setCursor(Qt::ArrowCursor);
	setToolTip(tr("Close tab"));
	setAttribute(Qt::WA_Hover, true);
	resize(sizeHint());
}

QSize TabCloseButton::sizeHint() const
{
	return { 16, 16 };
}

QSize TabCloseButton::minimumSizeHint() const
{
	return sizeHint();
}

void TabCloseButton::enterEvent(QEnterEvent *event)
{
	update();
	QAbstractButton::enterEvent(event);
}

void TabCloseButton::leaveEvent(QEvent *event)
{
	update();
	QAbstractButton::leaveEvent(event);
}

void TabCloseButton::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event)

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing, true);

	// Use the same color as the tab text, so that the cross is always readable whatever the theme
	const QColor color = palette().color(QPalette::WindowText);

	// Light background on hover / press
	const bool hovered = underMouse() && isEnabled();
	if (hovered || isDown()) {
		QColor background = color;
		background.setAlpha(isDown() ? 80 : 45);
		QPainterPath path;
		path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
		painter.fillPath(path, background);
	}

	// The cross itself
	const qreal size = 8.0;
	const QPointF center = QRectF(rect()).center();
	const QRectF cross(center.x() - size / 2, center.y() - size / 2, size, size);

	QPen pen(color, 1.6);
	pen.setCapStyle(Qt::RoundCap);
	painter.setPen(pen);
	painter.drawLine(cross.topLeft(), cross.bottomRight());
	painter.drawLine(cross.topRight(), cross.bottomLeft());
}
