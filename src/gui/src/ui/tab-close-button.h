#ifndef TAB_CLOSE_BUTTON_H
#define TAB_CLOSE_BUTTON_H

#include <QAbstractButton>


/**
 * Small "x" button used to close tabs.
 *
 * The cross is painted using the widget's palette instead of a fixed image, so it stays visible on both light and dark
 * themes (system dark mode, or a dark stylesheet theme such as QDarkStyleSheet).
 */
class TabCloseButton : public QAbstractButton
{
	Q_OBJECT

	public:
		explicit TabCloseButton(QWidget *parent = nullptr);
		QSize sizeHint() const override;
		QSize minimumSizeHint() const override;

	protected:
		void paintEvent(QPaintEvent *event) override;
		void enterEvent(QEnterEvent *event) override;
		void leaveEvent(QEvent *event) override;
};

#endif // TAB_CLOSE_BUTTON_H
