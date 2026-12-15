#ifndef TAB_GROUP_MANAGER_H
#define TAB_GROUP_MANAGER_H

#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>


class QIcon;
class QTabBar;
class QTabWidget;
class QWidget;

/**
 * A group of tabs, similar to the tab groups of web browsers.
 *
 * In the tab bar, a group is represented by a disabled "header" tab, drawn as a colored chip with the group name,
 * immediately followed by all the tabs of the group.
 */
struct TabGroup
{
	QString id;
	QString name;
	QColor color;
	bool collapsed = false;
	QPointer<QWidget> header;
	QList<QPointer<QWidget>> members;
};

/**
 * Keeps track of the tab groups of a QTabWidget, and keeps the tab widget consistent with them (header tabs, member
 * tabs contiguous after their header, hidden member tabs when a group is collapsed, etc.).
 */
class TabGroupManager : public QObject
{
	Q_OBJECT

	public:
		struct NamedColor
		{
			QString name;
			QColor color;
		};

		explicit TabGroupManager(QTabWidget *tabWidget);
		~TabGroupManager() override;

		// Colors
		static QList<NamedColor> presetColors();
		static QColor textColor(const QColor &background);
		static QIcon colorIcon(const QColor &color, int size = 12);

		// Only "groupable" tabs can be added to groups (by default, all tabs except group headers)
		void setGroupableFilter(std::function<bool(QWidget*)> filter);
		bool isGroupable(QWidget *widget) const;

		// Queries
		QList<TabGroup*> groups() const;
		TabGroup *group(const QString &id) const;
		TabGroup *groupOf(const QWidget *tab) const;
		TabGroup *groupOfHeader(const QWidget *widget) const;
		bool isHeader(const QWidget *widget) const;
		TabGroup *headerGroupAt(int index) const;
		TabGroup *memberGroupAt(int index) const;
		QList<QWidget*> members(const TabGroup *group) const;
		QString displayName(const TabGroup *group) const;
		QColor nextColor() const;
		int indexIgnoringHeaders(int n) const;
		int indexOf(const QWidget *widget) const;

		// Edition
		TabGroup *createGroup(const QList<QWidget*> &tabs, const QString &name = QString(), const QColor &color = QColor(), const QString &id = QString());
		void addToGroup(QWidget *tab, TabGroup *group);
		void removeFromGroup(QWidget *tab);
		void ungroup(TabGroup *group);
		void setName(TabGroup *group, const QString &name);
		void setColor(TabGroup *group, const QColor &color);
		void setCollapsed(TabGroup *group, bool collapsed);

		// Serialization
		QJsonObject toJson(const TabGroup *group) const;
		TabGroup *restoreGroup(const QJsonObject &json, const QList<QWidget*> &tabs);

	public slots:
		void toggleCollapsedAt(int index);
		void tabInserted(int index);
		void tabRemoved(int index);
		void tabDragFinished(int index);
		void currentChanged(int index);

	signals:
		void changed();

	private:
		QTabBar *tabBar() const;
		bool isSelectable(int index) const;
		TabGroup *groupAt(int index) const;
		void detach(QWidget *tab);
		void removeGroup(TabGroup *group);
		void updateHeader(TabGroup *group);
		void normalize();
		void scheduleCleanup();
		void cleanup();
		void notifyChanged();

	private:
		QTabWidget *m_tabWidget;
		QList<TabGroup*> m_groups;
		std::function<bool(QWidget*)> m_groupableFilter;
		bool m_internalChange = false;
		bool m_cleanupScheduled = false;
		bool m_changedScheduled = false;
};

#endif // TAB_GROUP_MANAGER_H
