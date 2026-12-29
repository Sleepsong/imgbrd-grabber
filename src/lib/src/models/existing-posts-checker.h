#ifndef EXISTING_POSTS_CHECKER_H
#define EXISTING_POSTS_CHECKER_H

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>


class Page;
class Profile;
class Site;

/**
 * Finds which files already have a post on a source, by searching that source for their MD5.
 *
 * The source is searched with "md5:hash1,hash2,...", as supported by Danbooru, so it gets one search per batch of
 * files and not one per file. Files found are remembered until the application closes; the others are searched again
 * on the next check, so that posts uploaded in the meantime are found.
 *
 * A search with no answer after the timeout (in milliseconds, 0 for none) is cancelled, which makes the page try the
 * source's next API, until none is left. Without it, a search that never got an answer, for example one sent on a
 * connection that the network dropped without telling either end, kept its files from being searched again until the
 * application restarted.
 */
class ExistingPostsChecker : public QObject
{
	Q_OBJECT

	public:
		explicit ExistingPostsChecker(Profile *profile, QObject *parent = nullptr, int timeout = 30000);
		~ExistingPostsChecker() override;

		/**
		 * Search a source for the given files.
		 * The ones found are sent with the "found" signal, once the source answered.
		 */
		void check(Site *site, const QStringList &md5s);

		/**
		 * Whether a previous check already found this file on this source.
		 */
		bool exists(const QString &site, const QString &md5) const;

		/**
		 * The searches to send to the source for the given files, ignoring invalid, duplicate and excluded ones.
		 */
		static QList<QStringList> batches(const QStringList &md5s, const QSet<QString> &exclude = {}, int batchSize = 100);

	signals:
		void found(const QString &site, const QSet<QString> &md5s);

	protected slots:
		void finishedLoading(Page *page);
		void failedLoading(Page *page);

	private:
		void startTimeout(Page *page);
		void done(Page *page);

		Profile *m_profile;
		int m_timeout;
		QHash<QString, QSet<QString>> m_found;
		QHash<QString, QSet<QString>> m_pending;
		QHash<Page*, QStringList> m_requests;
};

#endif // EXISTING_POSTS_CHECKER_H
