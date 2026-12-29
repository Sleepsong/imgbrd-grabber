#include <QFontMetricsF>
#include <QImage>
#include <QPixmap>
#include "ui/QBouton.h"
#include "catch.h"


static QImage renderButton(const QList<QBouton::Badge> &badges)
{
	QPixmap thumbnail(100, 100);
	thumbnail.fill(Qt::white);

	QBouton button(0, true, false, 0);
	button.scale(thumbnail, QSize(100, 100));
	button.setBadges(badges);
	return button.grab().toImage();
}

TEST_CASE("QBouton")
{
	SECTION("Badges are drawn in the top left corner")
	{
		const QColor green(0x16a34a);
		const QImage withBadge = renderButton({ { "NEW", green } });
		const QImage withoutBadge = renderButton({});

		// Inside the badge, before its text
		QFont font;
		font.setBold(true);
		font.setPointSizeF(font.pointSizeF() * 0.8);
		const int x = 3 + 3;
		const int y = 3 + qRound((QFontMetricsF(font).height() + 2) / 2);

		REQUIRE(withBadge.pixelColor(x, y) == green);
		REQUIRE(withoutBadge.pixelColor(x, y) == QColor(Qt::white));

		// The rest of the thumbnail is left alone
		REQUIRE(withBadge.pixelColor(80, 80) == QColor(Qt::white));
	}

	SECTION("The size hint does not depend on the current size")
	{
		QPixmap thumbnail(150, 110);
		thumbnail.fill(Qt::white);

		QBouton button(0, true, true, 3);
		button.scale(thumbnail, QSize(150, 150));
		const QSize expected = QSize(150, 110) / button.devicePixelRatio();
		REQUIRE(button.sizeHint() == expected);

		// Laid out smaller once, such as in place of a loading animation or in a hidden tab
		button.resize(30, 30);
		REQUIRE(button.sizeHint() == expected);

		button.resize(400, 400);
		REQUIRE(button.sizeHint() == expected);
	}
}
