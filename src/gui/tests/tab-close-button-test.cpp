#include <QImage>
#include <QPalette>
#include "ui/tab-close-button.h"
#include "catch.h"


TEST_CASE("TabCloseButton")
{
	SECTION("The cross uses the text color of the palette")
	{
		for (const QColor &textColor : { QColor(Qt::white), QColor(Qt::black) }) {
			TabCloseButton button;
			QPalette palette = button.palette();
			palette.setColor(QPalette::WindowText, textColor);
			palette.setColor(QPalette::Window, textColor == Qt::white ? QColor(0x202020) : QColor(0xf0f0f0));
			button.setPalette(palette);

			const QImage image = button.grab().toImage();
			const QColor center = image.pixelColor(image.width() / 2, image.height() / 2);
			REQUIRE(center.alpha() > 200);
			REQUIRE(qAbs(center.lightness() - textColor.lightness()) < 60);
		}
	}
}
