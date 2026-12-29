#include "models/existing-posts-checker.h"
#include <QRegularExpression>
#include <QTimer>
#include "logger.h"
#include "models/image.h"
#include "models/page.h"
#include "models/site.h"


ExistingPostsChecker::ExistingPostsChecker(Profile *profile, QObject *parent, int timeout)
	: QObject(parent), m_profile(profile), m_timeout(timeout)
{}

ExistingPostsChecker::~ExistingPostsChecker()
{
	for (auto it = m_requests.constBegin(); it != m_requests.constEnd(); ++it) {
		it.key()->abort();
	}
}

QList<QStringList> ExistingPostsChecker::batches(const QStringList &md5s, const QSet<QString> &exclude, int batchSize)
{
	static const QRegularExpression md5Rx(QStringLiteral("^[0-9a-f]{32}$"));

	QStringList hashes;
	QSet<QString> seen;
	for (const QString &md5 : md5s) {
		const QString hash = md5.trimmed().toLower();
		if (seen.contains(hash) || exclude.contains(hash) || !md5Rx.match(hash).hasMatch()) {
			continue;
		}
		seen.insert(hash);
		hashes.append(hash);
	}

	QList<QStringList> ret;
	for (int i = 0; i < hashes.count(); i += batchSize) {
		ret.append(hashes.mid(i, batchSize));
	}
	return ret;
}

void ExistingPostsChecker::check(Site *site, const QStringList &md5s)
{
	if (site == nullptr) {
		return;
	}

	const QString key = site->url();
	QSet<QString> &pending = m_pending[key];

	for (const QStringList &batch : batches(md5s, m_found.value(key) + pending)) {
		const QStringList tags { QStringLiteral("md5:") + batch.join(',') };
		auto *page = new Page(m_profile, site, QList<Site*> { site }, tags, 1, batch.count(), QStringList(), false, this);
		connect(page, &Page::finishedLoading, this, &ExistingPostsChecker::finishedLoading);
		connect(page, &Page::failedLoading, this, &ExistingPostsChecker::failedLoading);

		m_requests.insert(page, batch);
		for (const QString &md5 : batch) {
			pending.insert(md5);
		}

		startTimeout(page);
		page->load();
	}
}

void ExistingPostsChecker::startTimeout(Page *page)
{
	if (m_timeout <= 0) {
		return;
	}

	QTimer::singleShot(m_timeout, page, [this, page]() {
		if (!m_requests.contains(page)) {
			return;
		}

		// Cancelling makes the page fall back to the source's next API, or fail when none is left
		log(QStringLiteral("[%1] No answer after %2 ms when checking which posts are already on this source").arg(page->website()).arg(m_timeout), Logger::Warning);
		startTimeout(page);
		page->abort();
	});
}

bool ExistingPostsChecker::exists(const QString &site, const QString &md5) const
{
	return m_found.value(site).contains(md5.toLower());
}

void ExistingPostsChecker::finishedLoading(Page *page)
{
	if (!m_requests.contains(page)) {
		return;
	}

	const QStringList requested = m_requests.value(page);
	const QSet<QString> requestedSet(requested.constBegin(), requested.constEnd());
	const QString key = page->website();

	QSet<QString> found;
	for (const QSharedPointer<Image> &img : page->images()) {
		const QString md5 = img->md5().toLower();
		if (requestedSet.contains(md5)) {
			found.insert(md5);
		}
	}

	if (!page->errors().isEmpty() && page->images().isEmpty()) {
		log(QStringLiteral("[%1] Could not check which posts are already on this source: %2").arg(key, page->errors().join(", ")), Logger::Warning);
	} else {
		log(QStringLiteral("[%1] %2 of %3 posts checked are already on this source").arg(key).arg(found.count()).arg(requested.count()), Logger::Info);
	}

	m_found[key].unite(found);
	done(page);

	if (!found.isEmpty()) {
		emit this->found(key, found);
	}
}

void ExistingPostsChecker::failedLoading(Page *page)
{
	if (!m_requests.contains(page)) {
		return;
	}

	log(QStringLiteral("[%1] Could not check which posts are already on this source: %2").arg(page->website(), page->errors().join(", ")), Logger::Warning);
	done(page);
}

void ExistingPostsChecker::done(Page *page)
{
	QSet<QString> &pending = m_pending[page->website()];
	for (const QString &md5 : m_requests.take(page)) {
		pending.remove(md5);
	}
	page->deleteLater();
}
