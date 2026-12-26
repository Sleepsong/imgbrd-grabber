#include "ui/tab-group-manager.h"
#include <QApplication>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QScopedValueRollback>
#include <QSet>
#include <QTabBar>
#include <QTabWidget>
#include <QUuid>
#include <algorithm>


namespace
{
	/**
	 * Moving the current tab makes QTabWidget hide its page for a moment, which makes it lose the keyboard focus.
	 * This keeps the focus where it was when moving tabs programmatically.
	 */
	class FocusKeeper
	{
		public:
			explicit FocusKeeper(QWidget *container)
			{
				QWidget *focus = QApplication::focusWidget();
				if (focus != nullptr && container->isAncestorOf(focus)) {
					m_focus = focus;
				}
			}

			~FocusKeeper()
			{
				if (!m_focus.isNull() && m_focus->isVisible() && !m_focus->hasFocus()) {
					m_focus->setFocus(Qt::OtherFocusReason);
				}
			}

		private:
			QPointer<QWidget> m_focus;
	};
}


TabGroupManager::TabGroupManager(QTabWidget *tabWidget)
	: QObject(tabWidget), m_tabWidget(tabWidget)
{}

TabGroupManager::~TabGroupManager()
{
	qDeleteAll(m_groups);
}


QList<TabGroupManager::NamedColor> TabGroupManager::presetColors()
{
	return {
		{ tr("Blue"), QColor(0x3b82f6) },
		{ tr("Red"), QColor(0xef4444) },
		{ tr("Yellow"), QColor(0xeab308) },
		{ tr("Green"), QColor(0x16a34a) },
		{ tr("Pink"), QColor(0xec4899) },
		{ tr("Purple"), QColor(0xa855f7) },
		{ tr("Cyan"), QColor(0x0891b2) },
		{ tr("Orange"), QColor(0xea580c) },
		{ tr("Grey"), QColor(0x6b7280) },
	};
}

QColor TabGroupManager::textColor(const QColor &background)
{
	// Perceived brightness (YIQ), dark text on light backgrounds and white text on dark ones
	const int brightness = (background.red() * 299 + background.green() * 587 + background.blue() * 114) / 1000;
	return brightness >= 150 ? QColor(0x1f1f1f) : QColor(Qt::white);
}

QIcon TabGroupManager::colorIcon(const QColor &color, int size)
{
	const int scale = 2;
	QPixmap pixmap(size * scale, size * scale);
	pixmap.fill(Qt::transparent);
	pixmap.setDevicePixelRatio(scale);

	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.setPen(Qt::NoPen);
	painter.setBrush(color);
	painter.drawEllipse(QRectF(1, 1, size - 2, size - 2));
	painter.end();

	return QIcon(pixmap);
}


void TabGroupManager::setGroupableFilter(std::function<bool(QWidget*)> filter)
{
	m_groupableFilter = std::move(filter);
}

bool TabGroupManager::isGroupable(QWidget *widget) const
{
	if (widget == nullptr || isHeader(widget)) {
		return false;
	}
	return !m_groupableFilter || m_groupableFilter(widget);
}


QTabBar *TabGroupManager::tabBar() const
{
	return m_tabWidget->tabBar();
}

int TabGroupManager::indexOf(const QWidget *widget) const
{
	return widget != nullptr ? m_tabWidget->indexOf(widget) : -1;
}

bool TabGroupManager::isSelectable(int index) const
{
	return tabBar()->isTabVisible(index) && tabBar()->isTabEnabled(index);
}

QList<TabGroup*> TabGroupManager::groups() const
{
	QList<TabGroup*> ret = m_groups;
	std::stable_sort(ret.begin(), ret.end(), [this](TabGroup *a, TabGroup *b) {
		return indexOf(a->header) < indexOf(b->header);
	});
	return ret;
}

TabGroup *TabGroupManager::group(const QString &id) const
{
	if (id.isEmpty()) {
		return nullptr;
	}
	for (TabGroup *group : m_groups) {
		if (group->id == id) {
			return group;
		}
	}
	return nullptr;
}

TabGroup *TabGroupManager::groupOf(const QWidget *tab) const
{
	if (tab == nullptr) {
		return nullptr;
	}
	for (TabGroup *group : m_groups) {
		for (const QPointer<QWidget> &member : group->members) {
			if (member == tab) {
				return group;
			}
		}
	}
	return nullptr;
}

TabGroup *TabGroupManager::groupOfHeader(const QWidget *widget) const
{
	if (widget == nullptr) {
		return nullptr;
	}
	for (TabGroup *group : m_groups) {
		if (group->header == widget) {
			return group;
		}
	}
	return nullptr;
}

bool TabGroupManager::isHeader(const QWidget *widget) const
{
	return groupOfHeader(widget) != nullptr;
}

TabGroup *TabGroupManager::headerGroupAt(int index) const
{
	if (m_groups.isEmpty() || index < 0 || index >= m_tabWidget->count()) {
		return nullptr;
	}
	return groupOfHeader(m_tabWidget->widget(index));
}

TabGroup *TabGroupManager::memberGroupAt(int index) const
{
	if (m_groups.isEmpty() || index < 0 || index >= m_tabWidget->count()) {
		return nullptr;
	}
	return groupOf(m_tabWidget->widget(index));
}

TabGroup *TabGroupManager::groupAt(int index) const
{
	TabGroup *group = headerGroupAt(index);
	return group != nullptr ? group : memberGroupAt(index);
}

QList<QWidget*> TabGroupManager::members(const TabGroup *group) const
{
	QList<QWidget*> ret;
	if (group == nullptr) {
		return ret;
	}
	for (const QPointer<QWidget> &member : group->members) {
		if (indexOf(member) >= 0) {
			ret.append(member);
		}
	}
	std::stable_sort(ret.begin(), ret.end(), [this](QWidget *a, QWidget *b) {
		return indexOf(a) < indexOf(b);
	});
	return ret;
}

QString TabGroupManager::displayName(const TabGroup *group) const
{
	return group->name.isEmpty() ? tr("Unnamed group") : group->name;
}

QColor TabGroupManager::nextColor() const
{
	const QList<NamedColor> presets = presetColors();
	for (const NamedColor &preset : presets) {
		const bool used = std::any_of(m_groups.cbegin(), m_groups.cend(), [&preset](TabGroup *group) {
			return group->color == preset.color;
		});
		if (!used) {
			return preset.color;
		}
	}
	return presets[m_groups.count() % presets.count()].color;
}

int TabGroupManager::indexIgnoringHeaders(int n) const
{
	int current = 0;
	for (int i = 0; i < m_tabWidget->count(); ++i) {
		if (isHeader(m_tabWidget->widget(i))) {
			continue;
		}
		if (current == n) {
			return i;
		}
		current++;
	}
	return -1;
}


TabGroup *TabGroupManager::createGroup(const QList<QWidget*> &tabs, const QString &name, const QColor &color, const QString &id)
{
	// Only keep valid tabs, sorted by their position in the tab bar
	QList<QWidget*> valid;
	for (QWidget *tab : tabs) {
		if (indexOf(tab) >= 0 && isGroupable(tab) && !valid.contains(tab)) {
			valid.append(tab);
		}
	}
	if (valid.isEmpty()) {
		return nullptr;
	}
	std::stable_sort(valid.begin(), valid.end(), [this](QWidget *a, QWidget *b) {
		return indexOf(a) < indexOf(b);
	});

	// Remove the tabs from their previous groups
	for (QWidget *tab : qAsConst(valid)) {
		detach(tab);
	}

	auto *group = new TabGroup();
	group->id = id.isEmpty() || this->group(id) != nullptr ? QUuid::createUuid().toString(QUuid::WithoutBraces) : id;
	group->name = name;
	group->color = color.isValid() ? color : nextColor();
	for (QWidget *tab : qAsConst(valid)) {
		group->members.append(tab);
	}

	// The header is a disabled tab, inserted just before the first tab of the group
	auto *header = new QWidget();
	header->setObjectName(QStringLiteral("TabGroupHeader"));
	group->header = header;
	m_groups.append(group);
	{
		QScopedValueRollback<bool> guard(m_internalChange, true);
		const int index = m_tabWidget->insertTab(indexOf(valid.first()), header, QString());
		m_tabWidget->setTabEnabled(index, false);
	}

	updateHeader(group);
	cleanup();
	notifyChanged();

	return group;
}

void TabGroupManager::addToGroup(QWidget *tab, TabGroup *group)
{
	if (group == nullptr || !m_groups.contains(group) || indexOf(tab) < 0 || !isGroupable(tab) || groupOf(tab) == group) {
		return;
	}

	detach(tab);

	// Adding a tab to a collapsed group expands it, so the user sees where the tab went
	if (group->collapsed) {
		setCollapsed(group, false);
	}

	// Move the tab at the end of the group
	const QList<QWidget*> groupMembers = members(group);
	const int last = groupMembers.isEmpty() ? indexOf(group->header) : indexOf(groupMembers.last());
	const int from = indexOf(tab);
	const int to = from <= last ? last : last + 1;
	group->members.append(tab);
	if (from != to) {
		FocusKeeper focusKeeper(m_tabWidget);
		tabBar()->moveTab(from, to);
	}

	updateHeader(group);
	cleanup();
	notifyChanged();
}

void TabGroupManager::removeFromGroup(QWidget *tab)
{
	TabGroup *group = groupOf(tab);
	if (group == nullptr) {
		return;
	}

	detach(tab);
	updateHeader(group);

	// Normalizing moves the tab right after the group if it was in the middle of it
	cleanup();
	notifyChanged();
}

void TabGroupManager::ungroup(TabGroup *group)
{
	if (group == nullptr || !m_groups.contains(group)) {
		return;
	}

	removeGroup(group);
	tabBar()->update();
	notifyChanged();
}

void TabGroupManager::setName(TabGroup *group, const QString &name)
{
	if (group == nullptr || group->name == name) {
		return;
	}

	group->name = name;
	updateHeader(group);
	notifyChanged();
}

void TabGroupManager::setColor(TabGroup *group, const QColor &color)
{
	if (group == nullptr || !color.isValid() || group->color == color) {
		return;
	}

	group->color = color;
	tabBar()->update();
	notifyChanged();
}

void TabGroupManager::setCollapsed(TabGroup *group, bool collapsed)
{
	if (group == nullptr || group->collapsed == collapsed) {
		return;
	}

	QTabBar *bar = tabBar();
	const QList<QWidget*> groupMembers = members(group);

	// If the current tab is about to be hidden, select another tab first
	if (collapsed && groupMembers.contains(m_tabWidget->currentWidget())) {
		const int first = indexOf(group->header);
		const int last = indexOf(groupMembers.last());
		int target = -1;
		for (int i = last + 1; i < m_tabWidget->count() && target < 0; ++i) {
			if (isSelectable(i)) {
				target = i;
			}
		}
		for (int i = first - 1; i >= 0 && target < 0; --i) {
			if (isSelectable(i)) {
				target = i;
			}
		}

		// There is no other tab to show, so we can't collapse this group
		if (target < 0) {
			return;
		}

		m_tabWidget->setCurrentIndex(target);
	}

	group->collapsed = collapsed;
	for (QWidget *member : groupMembers) {
		bar->setTabVisible(indexOf(member), !collapsed);
	}

	updateHeader(group);
	notifyChanged();
}

void TabGroupManager::toggleCollapsedAt(int index)
{
	TabGroup *group = headerGroupAt(index);
	if (group != nullptr) {
		setCollapsed(group, !group->collapsed);
	}
}


QJsonObject TabGroupManager::toJson(const TabGroup *group) const
{
	QJsonObject json;
	json["id"] = group->id;
	json["name"] = group->name;
	json["color"] = group->color.name(QColor::HexRgb);
	json["collapsed"] = group->collapsed;
	return json;
}

TabGroup *TabGroupManager::restoreGroup(const QJsonObject &json, const QList<QWidget*> &tabs)
{
	const QColor color(json["color"].toString());
	TabGroup *group = createGroup(tabs, json["name"].toString(), color, json["id"].toString());
	if (group != nullptr && json["collapsed"].toBool()) {
		setCollapsed(group, true);
	}
	return group;
}


void TabGroupManager::tabInserted(int index)
{
	if (m_internalChange || m_groups.isEmpty()) {
		return;
	}

	QWidget *widget = m_tabWidget->widget(index);
	if (widget == nullptr || isHeader(widget) || groupOf(widget) != nullptr) {
		return;
	}

	// A tab opened next to a grouped tab joins its group, like in web browsers
	TabGroup *left = groupAt(index - 1);
	TabGroup *right = memberGroupAt(index + 1);
	const bool insideGroup = right != nullptr;
	if (left != nullptr && (right == nullptr || right == left) && !left->collapsed && isGroupable(widget)) {
		left->members.append(widget);
		updateHeader(left);
		notifyChanged();
	} else if (insideGroup) {
		// The tab was inserted in the middle of a group it can't join, so it needs to be moved out of it
		scheduleCleanup();
	}
}

void TabGroupManager::tabRemoved(int index)
{
	Q_UNUSED(index)

	if (!m_internalChange && !m_groups.isEmpty()) {
		scheduleCleanup();
	}
}

void TabGroupManager::tabDragFinished(int index)
{
	// The order of the tabs changed
	notifyChanged();

	if (m_groups.isEmpty()) {
		return;
	}

	QWidget *widget = m_tabWidget->widget(index);
	if (widget != nullptr && !isHeader(widget)) {
		TabGroup *oldGroup = groupOf(widget);
		TabGroup *newGroup = nullptr;

		// A tab dropped between two tabs of the same group joins it, and a tab moved at the end of its own group stays in it
		if (isGroupable(widget)) {
			TabGroup *left = groupAt(index - 1);
			TabGroup *right = memberGroupAt(index + 1);
			if (left != nullptr && !left->collapsed && (left == right || (right == nullptr && left == oldGroup))) {
				newGroup = left;
			}
		}

		if (newGroup != oldGroup) {
			detach(widget);
			if (newGroup != nullptr) {
				newGroup->members.append(widget);
				updateHeader(newGroup);
			}
			if (oldGroup != nullptr) {
				updateHeader(oldGroup);
			}
		}
	}

	// Moves tabs that were dropped in the middle of a group they can't join, removes groups that became empty, etc.
	cleanup();
}

void TabGroupManager::currentChanged(int index)
{
	if (m_groups.isEmpty()) {
		return;
	}

	QWidget *widget = m_tabWidget->widget(index);
	if (widget == nullptr) {
		return;
	}

	// Headers should never be selected, so we select the first tab of the group instead
	TabGroup *headerGroup = groupOfHeader(widget);
	if (headerGroup != nullptr) {
		const QList<QWidget*> groupMembers = members(headerGroup);
		if (!groupMembers.isEmpty()) {
			setCollapsed(headerGroup, false);
			m_tabWidget->setCurrentWidget(groupMembers.first());
		}
		return;
	}

	// Selecting a tab in a collapsed group (for example from the tab list) expands the group
	TabGroup *group = groupOf(widget);
	if (group != nullptr && group->collapsed) {
		setCollapsed(group, false);
	}
}


void TabGroupManager::detach(QWidget *tab)
{
	TabGroup *group = groupOf(tab);
	if (group == nullptr) {
		return;
	}

	group->members.removeAll(tab);

	// Tabs removed from a collapsed group should be visible again
	const int index = indexOf(tab);
	if (index >= 0 && !tabBar()->isTabVisible(index)) {
		tabBar()->setTabVisible(index, true);
	}
}

void TabGroupManager::removeGroup(TabGroup *group)
{
	QTabBar *bar = tabBar();
	for (QWidget *member : members(group)) {
		bar->setTabVisible(indexOf(member), true);
	}

	m_groups.removeAll(group);

	QWidget *header = group->header;
	if (header != nullptr) {
		const int index = indexOf(header);
		if (index >= 0) {
			QScopedValueRollback<bool> guard(m_internalChange, true);
			m_tabWidget->removeTab(index);
		}
		header->deleteLater();
	}

	delete group;
}

void TabGroupManager::updateHeader(TabGroup *group)
{
	const int index = indexOf(group->header);
	if (index < 0) {
		return;
	}

	// Setting the text also forces the tab bar to re-layout, as the header size might have changed
	QString text = group->name;
	text.replace('&', QStringLiteral("&&"));
	m_tabWidget->setTabText(index, text);

	const int count = members(group).count();
	const QString tabs = count == 1 ? tr("1 tab") : tr("%1 tabs").arg(count);
	const QString action = group->collapsed ? tr("Click to expand") : tr("Click to collapse");
	m_tabWidget->setTabToolTip(index, QStringLiteral("%1 (%2)\n%3").arg(displayName(group), tabs, action));

	if (m_tabWidget->isTabEnabled(index)) {
		m_tabWidget->setTabEnabled(index, false);
	}

	tabBar()->update();
}

void TabGroupManager::normalize()
{
	if (m_groups.isEmpty()) {
		return;
	}

	QScopedValueRollback<bool> guard(m_internalChange, true);
	QTabBar *bar = tabBar();

	// Build the expected order: each header immediately followed by its tabs, keeping the order of everything else
	QList<QWidget*> current;
	for (int i = 0; i < m_tabWidget->count(); ++i) {
		current.append(m_tabWidget->widget(i));
	}
	QList<QWidget*> expected;
	QSet<QWidget*> placed;
	for (QWidget *widget : qAsConst(current)) {
		if (placed.contains(widget)) {
			continue;
		}

		TabGroup *headerGroup = groupOfHeader(widget);
		if (headerGroup != nullptr) {
			expected.append(widget);
			placed.insert(widget);
			for (QWidget *other : qAsConst(current)) {
				if (!placed.contains(other) && groupOf(other) == headerGroup) {
					expected.append(other);
					placed.insert(other);
				}
			}
			continue;
		}

		// Group members are placed after their header
		TabGroup *group = groupOf(widget);
		if (group != nullptr && indexOf(group->header) >= 0) {
			continue;
		}

		expected.append(widget);
		placed.insert(widget);
	}

	// Move the tabs to match the expected order
	FocusKeeper focusKeeper(m_tabWidget);
	for (int i = 0; i < expected.count(); ++i) {
		const int from = indexOf(expected[i]);
		if (from >= 0 && from != i) {
			bar->moveTab(from, i);
		}
	}

	// Make sure that the tabs' visibility matches the state of their group
	for (TabGroup *group : qAsConst(m_groups)) {
		for (QWidget *member : members(group)) {
			const int index = indexOf(member);
			if (bar->isTabVisible(index) == group->collapsed) {
				bar->setTabVisible(index, !group->collapsed);
			}
		}
	}
}

void TabGroupManager::scheduleCleanup()
{
	if (m_cleanupScheduled) {
		return;
	}

	m_cleanupScheduled = true;
	QMetaObject::invokeMethod(this, &TabGroupManager::cleanup, Qt::QueuedConnection);
}

void TabGroupManager::cleanup()
{
	m_cleanupScheduled = false;
	bool hasChanged = false;

	const QList<TabGroup*> groups = m_groups;
	for (TabGroup *group : groups) {
		// Remove closed tabs
		const int before = group->members.count();
		for (auto it = group->members.begin(); it != group->members.end();) {
			if (it->isNull() || indexOf(*it) < 0) {
				it = group->members.erase(it);
			} else {
				++it;
			}
		}

		// Remove groups that became empty
		if (group->header.isNull() || indexOf(group->header) < 0 || group->members.isEmpty()) {
			removeGroup(group);
			hasChanged = true;
		} else if (group->members.count() != before) {
			updateHeader(group);
			hasChanged = true;
		}
	}

	normalize();
	tabBar()->update();

	if (hasChanged) {
		notifyChanged();
	}
}

void TabGroupManager::notifyChanged()
{
	if (m_changedScheduled) {
		return;
	}

	// Many changes can happen at once (closing a group, etc.), so we only notify once
	m_changedScheduled = true;
	QMetaObject::invokeMethod(this, [this]() {
		m_changedScheduled = false;
		emit changed();
	}, Qt::QueuedConnection);
}
