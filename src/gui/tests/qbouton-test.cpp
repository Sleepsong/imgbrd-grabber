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
}
