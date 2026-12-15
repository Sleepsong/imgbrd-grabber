#ifndef TABS_LOADER_H
#define TABS_LOADER_H

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QString>


class DownloadQueue;
class Profile;
class SearchTab;
class MainWindow;
class QVariant;
class QWidget;
class TabGroupManager;

class TabsLoader
{
	public:
		static bool load(const QString &path, QList<SearchTab*> &allTabs, QVariant &currentTab, Profile *profile, DownloadQueue *downloadQueue, MainWindow *parent, QJsonArray *groups = nullptr, QHash<SearchTab*, QString> *tabGroups = nullptr);
		static SearchTab *loadTab(QJsonObject info, Profile *profile, DownloadQueue *downloadQueue, MainWindow *parent, bool preload);
		static bool save(const QString &path, QList<SearchTab*> &allTabs, QWidget *currentTab, TabGroupManager *groups = nullptr);
};

#endif // TABS_LOADER_H
