#include "tab-selector.h"
#include <QAction>
#include <QMenu>
#include <QTabWidget>
#include "tabs/search-tab.h"
#include "ui/click-menu.h"
#include "ui/qclosabletabwidget.h"
#include "ui/tab-group-manager.h"


TabSelector::TabSelector(QTabWidget *tabWidget, QPushButton *backButton, QWidget *parent)
	: QPushButton(parent), m_tabWidget(tabWidget), m_backButton(backButton)
{
	m_menu = new ClickMenu(this);
	m_menu->setStyleSheet("QMenu { menu-scrollable: 1; }");
	connect(m_menu, &ClickMenu::aboutToShow, this, &TabSelector::menuAboutToShow);
	connect(m_menu, &ClickMenu::triggered, this, &TabSelector::actionTriggered);
	connect(m_menu, &ClickMenu::triggeredMiddle, this, &TabSelector::actionTriggeredMiddle);
	setMenu(m_menu);

	if (m_backButton != nullptr) {
		connect(m_backButton, &QPushButton::clicked, this, &TabSelector::back);
	}

	connect(m_tabWidget, &QTabWidget::currentChanged, this, &TabSelector::tabChanged);

	// Keep the counter up-to-date when tabs are added or removed
	auto *closableTabWidget = qobject_cast<QClosableTabWidget*>(m_tabWidget);
	if (closableTabWidget != nullptr) {
		m_groups = closableTabWidget->groups();
		connect(closableTabWidget, &QClosableTabWidget::tabCountChanged, this, &TabSelector::updateCounter);
	}

	updateCounter();
}

bool TabSelector::isGroupHeader(QWidget *widget) const
{
	return m_groups != nullptr && m_groups->isHeader(widget);
}

void TabSelector::setShowTabCount(bool showTabCount)
{
	m_showTabCount = showTabCount;
}

void TabSelector::markStaticTab(QWidget *tab)
{
	m_staticTabs.append(tab);
}

void TabSelector::updateCounter()
{
	if (m_showTabCount) {
		int tabCount = 0;
		for (int i = 0; i < m_tabWidget->count(); ++i) {
			QWidget *widget = m_tabWidget->widget(i);
			if (!m_staticTabs.contains(widget) && !isGroupHeader(widget)) {
				tabCount++;
			}
		}
		const QString count = QString::number(tabCount);
		setText(count);
		setMaximumWidth(23 + 7 * count.length());
	} else {
		setMaximumWidth(20);
	}
}

void TabSelector::tabChanged(int index)
{
	Q_UNUSED(index)

	m_lastTab = nullptr;
	m_backButton->hide();
}

void TabSelector::back()
{
	if (m_lastTab != nullptr) {
		m_tabWidget->setCurrentWidget(m_lastTab);
	}
}

void TabSelector::menuAboutToShow()
{
	m_menu->clear();
	QWidget *current = m_tabWidget->currentWidget();

	// Add static tabs at the beginning
	for (QWidget *widget : m_staticTabs) {
		QAction *action = m_menu->addAction(widget->windowTitle());
		action->setData(QVariant::fromValue(widget));
		if (widget == current) {
			action->setEnabled(false);
		}
	}

	// Add "dynamic" tabs
	bool separatorAdded = false;
	for (int i = 0; i < m_tabWidget->count(); ++i) {
		QWidget *widget = m_tabWidget->widget(i);
		if (m_staticTabs.contains(widget) || isGroupHeader(widget)) {
			continue;
		}

		// Add separator if necessary
		if (!separatorAdded && !m_staticTabs.isEmpty()) {
			m_menu->addSeparator();
			separatorAdded = true;
		}

		QAction *action = m_menu->addAction(widget->windowTitle());

		// Show the color of the tab's group
		TabGroup *group = m_groups != nullptr ? m_groups->groupOf(widget) : nullptr;
		if (group != nullptr) {
			action->setIcon(TabGroupManager::colorIcon(group->color));
			action->setToolTip(m_groups->displayName(group));
		}

		action->setData(QVariant::fromValue(widget));
		if (widget == current) {
			action->setEnabled(false);
		}
	}
}

void TabSelector::actionTriggered(QAction *action)
{
	auto *widget = action->data().value<QWidget*>();
	if (widget == nullptr) {
		return;
	}

	QWidget *lastTab = m_tabWidget->currentWidget();
	if (widget != lastTab) {
		m_tabWidget->setCurrentWidget(widget);
		m_lastTab = lastTab;

		m_backButton->show();
	}
}

void TabSelector::actionTriggeredMiddle(QAction *action)
{
	auto *widget = action->data().value<QWidget*>();
	if (widget == nullptr) {
		return;
	}

	if (!m_staticTabs.contains(widget)) {
		widget->close();
	}
}
