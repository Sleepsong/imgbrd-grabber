#include <QApplication>
#include <QJsonObject>
#include <QMouseEvent>
#include <QTabBar>
#include "ui/qclosabletabwidget.h"
#include "ui/tab-group-manager.h"
#include "catch.h"


namespace
{
	struct TabsFixture
	{
		QClosableTabWidget tabWidget { nullptr };
		QList<QWidget*> tabs;

		explicit TabsFixture(int count = 5)
		{
			tabWidget.setMovable(true);
			tabWidget.resize(1200, 200);
			for (int i = 0; i < count; ++i) {
				const QString name(QChar('A' + i));
				auto *tab = new QWidget();
				tab->setObjectName(name);
				tabWidget.addTab(tab, name);
				tabs.append(tab);
			}
			tabWidget.show();
			processEvents();
		}

		TabGroupManager *groups() const
		{
			return tabWidget.groups();
		}

		QWidget *tab(char name) const
		{
			return tabs[name - 'A'];
		}

		int indexOf(char name) const
		{
			return tabWidget.indexOf(tab(name));
		}

		// Text representation of the tab bar: "[name]" for group headers, "(X)" for hidden tabs
		QString order() const
		{
			QStringList ret;
			for (int i = 0; i < tabWidget.count(); ++i) {
				QWidget *widget = tabWidget.widget(i);
				TabGroup *header = groups()->groupOfHeader(widget);
				if (header != nullptr) {
					ret.append("[" + header->name + "]");
				} else if (!tabWidget.tabBar()->isTabVisible(i)) {
					ret.append("(" + widget->objectName() + ")");
				} else {
					ret.append(widget->objectName());
				}
			}
			return ret.join(' ');
		}

		static void processEvents()
		{
			QCoreApplication::processEvents();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QCoreApplication::processEvents();
		}

		void click(int index) const
		{
			QTabBar *bar = tabWidget.tabBar();
			const QPoint pos = bar->tabRect(index).center();
			QMouseEvent press(QEvent::MouseButtonPress, pos, bar->mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(bar, &press);
			QMouseEvent release(QEvent::MouseButtonRelease, pos, bar->mapToGlobal(pos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
			QApplication::sendEvent(bar, &release);
			processEvents();
		}

		// Drag the tab "name" so that its left edge ends up at "x"
		void drag(char name, int x) const
		{
			QTabBar *bar = tabWidget.tabBar();
			const QRect rect = bar->tabRect(indexOf(name));
			const QPoint start = rect.center();
			const QPoint end(start.x() + (x - rect.left()), start.y());

			QMouseEvent press(QEvent::MouseButtonPress, start, bar->mapToGlobal(start), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(bar, &press);
			const int steps = 30;
			for (int i = 1; i <= steps; ++i) {
				const QPoint pos(start.x() + (end.x() - start.x()) * i / steps, start.y());
				QMouseEvent move(QEvent::MouseMove, pos, bar->mapToGlobal(pos), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
				QApplication::sendEvent(bar, &move);
			}
			QMouseEvent release(QEvent::MouseButtonRelease, end, bar->mapToGlobal(end), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
			QApplication::sendEvent(bar, &release);
			processEvents();
		}
	};
}


TEST_CASE("TabGroupManager")
{
	TabsFixture f;
	TabGroupManager *groups = f.groups();
	QTabBar *bar = f.tabWidget.tabBar();

	REQUIRE(f.order() == QString("A B C D E"));

	SECTION("Create a group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G", QColor(Qt::red));
		REQUIRE(group != nullptr);
		REQUIRE(f.order() == QString("A [G] B C D E"));
		REQUIRE(groups->groups().count() == 1);
		REQUIRE(groups->groupOf(f.tab('B')) == group);
		REQUIRE(groups->groupOf(f.tab('C')) == group);
		REQUIRE(groups->groupOf(f.tab('A')) == nullptr);
		REQUIRE(groups->members(group) == QList<QWidget*> { f.tab('B'), f.tab('C') });
		REQUIRE(groups->headerGroupAt(1) == group);
		REQUIRE(!bar->isTabEnabled(1));
		REQUIRE(group->color == QColor(Qt::red));
	}

	SECTION("Create a group from tabs that are not next to each other")
	{
		groups->createGroup({ f.tab('D'), f.tab('A') }, "G");
		REQUIRE(f.order() == QString("[G] A D B C E"));
	}

	SECTION("Create a group with tabs from another group")
	{
		groups->createGroup({ f.tab('A'), f.tab('B'), f.tab('C') }, "G1");
		groups->createGroup({ f.tab('B') }, "G2");
		REQUIRE(f.order() == QString("[G1] A C [G2] B D E"));

		// Moving the last tab of a group to another group removes the first one
		groups->createGroup({ f.tab('A'), f.tab('C') }, "G3");
		REQUIRE(f.order() == QString("[G3] A C [G2] B D E"));
		REQUIRE(groups->groups().count() == 2);
	}

	SECTION("Default colors are not re-used")
	{
		TabGroup *g1 = groups->createGroup({ f.tab('A') });
		TabGroup *g2 = groups->createGroup({ f.tab('B') });
		REQUIRE(g1->color.isValid());
		REQUIRE(g2->color.isValid());
		REQUIRE(g1->color != g2->color);
	}

	SECTION("Collapse and expand a group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		f.tabWidget.setCurrentWidget(f.tab('C'));

		groups->setCollapsed(group, true);
		REQUIRE(group->collapsed);
		REQUIRE(f.order() == QString("A [G] (B) (C) D E"));
		REQUIRE(f.tabWidget.currentWidget() == f.tab('D'));

		groups->setCollapsed(group, false);
		REQUIRE(!group->collapsed);
		REQUIRE(f.order() == QString("A [G] B C D E"));
		REQUIRE(f.tabWidget.currentWidget() == f.tab('D'));
	}

	SECTION("Collapsing the last group selects the previous tab")
	{
		TabGroup *group = groups->createGroup({ f.tab('D'), f.tab('E') }, "G");
		f.tabWidget.setCurrentWidget(f.tab('E'));

		groups->setCollapsed(group, true);
		REQUIRE(f.tabWidget.currentWidget() == f.tab('C'));
	}

	SECTION("Clicking on the group header toggles it")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		f.tabWidget.setCurrentWidget(f.tab('A'));

		f.click(1);
		REQUIRE(group->collapsed);
		REQUIRE(f.tabWidget.currentWidget() == f.tab('A'));

		f.click(1);
		REQUIRE(!group->collapsed);
		REQUIRE(f.tabWidget.currentWidget() == f.tab('A'));
	}

	SECTION("Selecting a hidden tab expands its group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		f.tabWidget.setCurrentWidget(f.tab('A'));
		groups->setCollapsed(group, true);

		f.tabWidget.setCurrentWidget(f.tab('C'));
		REQUIRE(!group->collapsed);
		REQUIRE(f.order() == QString("A [G] B C D E"));
		REQUIRE(f.tabWidget.currentWidget() == f.tab('C'));
	}

	SECTION("Selecting a group header selects its first tab instead")
	{
		groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		f.tabWidget.setCurrentIndex(1);
		REQUIRE(f.tabWidget.currentWidget() == f.tab('B'));
	}

	SECTION("New tabs opened next to a grouped tab join the group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		auto *middle = new QWidget();
		middle->setObjectName("X");
		f.tabWidget.insertTab(f.indexOf('B') + 1, middle, "X");
		REQUIRE(groups->groupOf(middle) == group);

		auto *end = new QWidget();
		end->setObjectName("Y");
		f.tabWidget.insertTab(f.indexOf('C') + 1, end, "Y");
		REQUIRE(groups->groupOf(end) == group);

		auto *before = new QWidget();
		before->setObjectName("Z");
		f.tabWidget.insertTab(1, before, "Z");
		REQUIRE(groups->groupOf(before) == nullptr);

		f.processEvents();
		REQUIRE(f.order() == QString("A Z [G] B X C Y D E"));
	}

	SECTION("Tabs that can't be grouped are moved out of groups")
	{
		groups->setGroupableFilter([&f](QWidget *widget) { return widget != f.tab('E'); });
		groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		auto *other = new QWidget();
		other->setObjectName("X");
		groups->setGroupableFilter([other](QWidget *widget) { return widget != other; });
		f.tabWidget.insertTab(f.indexOf('B') + 1, other, "X");
		f.processEvents();

		REQUIRE(groups->groupOf(other) == nullptr);
		REQUIRE(f.order() == QString("A [G] B C X D E"));

		REQUIRE(groups->createGroup({ other }) == nullptr);
	}

	SECTION("Closing the last tab of a group removes the group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		delete f.tab('B');
		f.processEvents();
		REQUIRE(f.order() == QString("A [G] C D E"));
		REQUIRE(groups->members(group).count() == 1);

		delete f.tab('C');
		f.processEvents();
		REQUIRE(f.order() == QString("A D E"));
		REQUIRE(groups->groups().isEmpty());
	}

	SECTION("Remove a tab from its group")
	{
		TabGroup *group = groups->createGroup({ f.tab('A'), f.tab('B'), f.tab('C') }, "G");

		groups->removeFromGroup(f.tab('B'));
		REQUIRE(groups->groupOf(f.tab('B')) == nullptr);
		REQUIRE(f.order() == QString("[G] A C B D E"));

		groups->removeFromGroup(f.tab('C'));
		REQUIRE(f.order() == QString("[G] A C B D E"));

		groups->removeFromGroup(f.tab('A'));
		REQUIRE(f.order() == QString("A C B D E"));
		REQUIRE(groups->groups().isEmpty());
		Q_UNUSED(group)
	}

	SECTION("Add a tab to an existing group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		groups->addToGroup(f.tab('E'), group);
		REQUIRE(f.order() == QString("A [G] B C E D"));

		groups->addToGroup(f.tab('A'), group);
		REQUIRE(f.order() == QString("[G] B C E A D"));
		REQUIRE(groups->members(group).count() == 4);
	}

	SECTION("Adding a tab to a collapsed group expands it")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		groups->setCollapsed(group, true);

		groups->addToGroup(f.tab('E'), group);
		REQUIRE(!group->collapsed);
		REQUIRE(f.order() == QString("A [G] B C E D"));
	}

	SECTION("Ungroup")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		groups->setCollapsed(group, true);

		groups->ungroup(group);
		f.processEvents();
		REQUIRE(f.order() == QString("A B C D E"));
		REQUIRE(groups->groups().isEmpty());
	}

	SECTION("Rename and change color")
	{
		TabGroup *group = groups->createGroup({ f.tab('B') }, "G");
		groups->setName(group, "Renamed & co");
		groups->setColor(group, QColor(Qt::green));

		REQUIRE(group->name == QString("Renamed & co"));
		REQUIRE(group->color == QColor(Qt::green));
		REQUIRE(f.tabWidget.tabText(1) == QString("Renamed && co"));
	}

	SECTION("Dragging a tab between two tabs of a group adds it to the group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		f.drag('E', bar->tabRect(f.indexOf('C')).left() + 3);
		REQUIRE(f.order() == QString("A [G] B E C D"));
		REQUIRE(groups->groupOf(f.tab('E')) == group);
	}

	SECTION("Dragging a tab out of its group removes it from the group")
	{
		groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		f.drag('B', bar->tabRect(f.indexOf('E')).right());
		REQUIRE(f.order() == QString("A [G] C D E B"));
		REQUIRE(groups->groupOf(f.tab('B')) == nullptr);
	}

	SECTION("Dragging a tab at the end of its group keeps it in the group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");

		f.drag('B', bar->tabRect(f.indexOf('C')).left() + 3);
		REQUIRE(f.order() == QString("A [G] C B D E"));
		REQUIRE(groups->groupOf(f.tab('B')) == group);
	}

	SECTION("Dragging a tab past a collapsed group does not add it to the group")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		f.tabWidget.setCurrentWidget(f.tab('A'));
		groups->setCollapsed(group, true);

		SECTION("Dropped right after the group header")
		{
			// The tab bar puts the tab between the header and the hidden tabs, so it needs to be moved after them
			f.drag('A', bar->tabRect(f.indexOf('A')).left() + bar->tabRect(1).width() + 3);
			REQUIRE(groups->groupOf(f.tab('A')) == nullptr);
			REQUIRE(f.order() == QString("[G] (B) (C) A D E"));
		}

		SECTION("Dropped after the next tab")
		{
			f.drag('A', bar->tabRect(f.indexOf('D')).left() + 3);
			REQUIRE(groups->groupOf(f.tab('A')) == nullptr);
			REQUIRE(f.order() == QString("[G] (B) (C) D A E"));
		}
	}

	SECTION("Tab indexes ignoring headers")
	{
		groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		REQUIRE(groups->indexIgnoringHeaders(0) == f.indexOf('A'));
		REQUIRE(groups->indexIgnoringHeaders(1) == f.indexOf('B'));
		REQUIRE(groups->indexIgnoringHeaders(4) == f.indexOf('E'));
		REQUIRE(groups->indexIgnoringHeaders(5) == -1);
	}

	SECTION("Serialization")
	{
		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G", QColor("#123456"));
		groups->setCollapsed(group, true);
		const QJsonObject json = groups->toJson(group);
		REQUIRE(json["name"].toString() == QString("G"));
		REQUIRE(json["color"].toString() == QString("#123456"));
		REQUIRE(json["collapsed"].toBool());

		const QString id = group->id;
		groups->ungroup(group);
		f.processEvents();
		REQUIRE(f.order() == QString("A B C D E"));

		TabGroup *restored = groups->restoreGroup(json, { f.tab('B'), f.tab('C') });
		REQUIRE(restored != nullptr);
		REQUIRE(restored->id == id);
		REQUIRE(restored->name == QString("G"));
		REQUIRE(restored->color == QColor("#123456"));
		REQUIRE(restored->collapsed);
		REQUIRE(f.order() == QString("A [G] (B) (C) D E"));
	}

	SECTION("Changes are notified once")
	{
		int changes = 0;
		QObject::connect(groups, &TabGroupManager::changed, [&changes]() { changes++; });

		TabGroup *group = groups->createGroup({ f.tab('B'), f.tab('C') }, "G");
		groups->setName(group, "H");
		groups->setCollapsed(group, true);
		f.processEvents();

		REQUIRE(changes == 1);
	}
}
