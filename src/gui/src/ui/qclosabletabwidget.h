#ifndef QCLOSABLE_TAB_WIDGET_H
#define QCLOSABLE_TAB_WIDGET_H

#include <QTabWidget>


class GroupTabBar;
class TabGroupManager;

class QClosableTabWidget : public QTabWidget
{
	Q_OBJECT

	public:
		explicit QClosableTabWidget(QWidget *parent);
		bool eventFilter(QObject *o, QEvent *e) override;
		TabGroupManager *groups() const;

	protected:
		void tabInserted(int index) override;
		void tabRemoved(int index) override;

	signals:
		void tabCountChanged();

	private:
		GroupTabBar *m_tabBar;
		TabGroupManager *m_groups;
};

#endif // QCLOSABLE_TAB_WIDGET_H
