#ifndef SEARCH_VIEWS_H
#define SEARCH_VIEWS_H

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QStringList>


/**
 * Remembers when each tag search was last viewed on each site, so that posts published since then can be marked as new.
 */
class SearchViews
{
	public:
		explicit SearchViews(QString file, int maxEntries = 2000);

		bool load();
		bool save() const;

		/**
		 * Normalize a search so that equivalent searches share the same entry.
		 * The tag order and the sort order of the results do not change which posts are new.
		 */
		static QString key(const QStringList &tags);

		QDateTime lastViewed(const QString &site, const QStringList &tags) const;
		void setLastViewed(const QString &site, const QStringList &tags, const QDateTime &date);
		int count() const;

	private:
		void prune();

	private:
		QString m_file;
		int m_maxEntries;
		QHash<QString, QHash<QString, QDateTime>> m_views; // site => search key => last view
};

#endif // SEARCH_VIEWS_H
