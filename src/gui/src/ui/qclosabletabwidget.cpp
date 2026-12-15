#include "ui/qclosabletabwidget.h"
#include <QMouseEvent>
#include <QTabBar>
#include "tabs/search-tab.h"
#include "ui/group-tab-bar.h"
#include "ui/tab-group-manager.h"


QClosableTabWidget::QClosableTabWidget(QWidget *parent)
	: QTabWidget(parent)
{
	// Tab groups support
	m_tabBar = new GroupTabBar(this);
	setTabBar(m_tabBar);
	m_groups = new TabGroupManager(this);
	m_tabBar->setGroupManager(m_groups);
	connect(m_tabBar, &GroupTabBar::groupHeaderClicked, m_groups, &TabGroupManager::toggleCollapsedAt);
	connect(m_tabBar, &GroupTabBar::tabDragFinished, m_groups, &TabGroupManager::tabDragFinished);
	connect(this, &QTabWidget::currentChanged, m_groups, &TabGroupManager::currentChanged);

	tabBar()->installEventFilter(this);
}

TabGroupManager *QClosableTabWidget::groups() const
{
	return m_groups;
}

void QClosableTabWidget::tabInserted(int index)
{
	QTabWidget::tabInserted(index);
	m_groups->tabInserted(index);
	emit tabCountChanged();
}

void QClosableTabWidget::tabRemoved(int index)
{
	QTabWidget::tabRemoved(index);
	m_groups->tabRemoved(index);
	emit tabCountChanged();
}

bool QClosableTabWidget::eventFilter(QObject *o, QEvent *e)
{
	if (o == tabBar() && e->type() == QEvent::MouseButtonPress) {
		auto *mouseEvent = dynamic_cast<QMouseEvent*>(e);
		if (mouseEvent != nullptr && mouseEvent->button() == Qt::MiddleButton) {
			const int index = tabBar()->tabAt(mouseEvent->pos());
			QWidget *w = widget(index);
			SearchTab *tab = dynamic_cast<SearchTab*>(w);

			// Non-closable tabs have a maximum width of 16777214 (default: 16777215)
			if (tab != nullptr && !tab->isLocked() && w->maximumWidth() != 16777214) {
				w->close();
				removeTab(index);
				return true;
			}
		}
	}

	return QTabWidget::eventFilter(o, e);
}
