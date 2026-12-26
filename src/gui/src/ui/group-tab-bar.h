#ifndef GROUP_TAB_BAR_H
#define GROUP_TAB_BAR_H

#include <QTabBar>


struct TabGroup;
class TabGroupManager;

/**
 * Tab bar able to display tab groups: group headers are drawn as colored "chips" containing the group name, and the
 * tabs of each group are underlined with the group color.
 *
 * Clicking a group header emits `groupHeaderClicked()` (used to collapse or expand the group), and dropping a tab after
 * dragging it emits `tabDragFinished()` (used to add or remove it from groups depending on where it was dropped).
 */
class GroupTabBar : public QTabBar
{
	Q_OBJECT

	public:
		explicit GroupTabBar(QWidget *parent = nullptr);
		void setGroupManager(TabGroupManager *manager);

	protected:
		QSize tabSizeHint(int index) const override;
		QSize minimumTabSizeHint(int index) const override;
		void initStyleOption(QStyleOptionTab *option, int tabIndex) const override;
		void paintEvent(QPaintEvent *event) override;
		void mousePressEvent(QMouseEvent *event) override;
		void mouseReleaseEvent(QMouseEvent *event) override;
		void mouseDoubleClickEvent(QMouseEvent *event) override;
		bool event(QEvent *event) override;

	signals:
		void groupHeaderClicked(int index);
		void tabDragFinished(int index);

	private slots:
		void trackMovedTab(int from, int to);

	private:
		bool isVertical() const;
		QFont chipFont() const;
		QSize chipSize(const TabGroup *group) const;
		QRect chipRect(int index, const TabGroup *group) const;
		void paintGroup(QPainter &painter, const TabGroup *group);

	private:
		TabGroupManager *m_groups = nullptr;
		bool m_painting = false;
		int m_pressedIndex = -1;
		bool m_pressedTabMoved = false;
		int m_hoveredHeader = -1;
};

#endif // GROUP_TAB_BAR_H
