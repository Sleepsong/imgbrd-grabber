#include "models/history/search-views.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <utility>
#include "utils/file-utils.h"


SearchViews::SearchViews(QString file, int maxEntries)
	: m_file(std::move(file)), m_maxEntries(maxEntries)
{
	load();
}

bool SearchViews::load()
{
	QFile f(m_file);
	if (!f.open(QFile::ReadOnly)) {
		return false;
	}

	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
	f.close();
	if (!doc.isObject()) {
		return false;
	}

	m_views.clear();
	const QJsonObject sites = doc.object()["sites"].toObject();
	for (auto site = sites.constBegin(); site != sites.constEnd(); ++site) {
		const QJsonObject searches = site.value().toObject();
		for (auto search = searches.constBegin(); search != searches.constEnd(); ++search) {
			const QDateTime date = QDateTime::fromString(search.value().toString(), Qt::ISODateWithMs);
			if (date.isValid()) {
				m_views[site.key()].insert(search.key(), date);
			}
		}
	}

	return true;
}

bool SearchViews::save() const
{
	QJsonObject sites;
	for (auto site = m_views.constBegin(); site != m_views.constEnd(); ++site) {
		QJsonObject searches;
		for (auto search = site.value().constBegin(); search != site.value().constEnd(); ++search) {
			searches.insert(search.key(), search.value().toUTC().toString(Qt::ISODateWithMs));
		}
		sites.insert(site.key(), searches);
	}

	QJsonObject full;
	full["version"] = 1;
	full["sites"] = sites;

	return safeWriteFile(m_file, QJsonDocument(full).toJson(QJsonDocument::Compact));
}

QString SearchViews::key(const QStringList &tags)
{
	QStringList normalized;
	for (const QString &tag : tags) {
		const QString trimmed = tag.trimmed().toLower();
		if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("order:")) || trimmed.startsWith(QLatin1String("sort:"))) {
			continue;
		}
		if (!normalized.contains(trimmed)) {
			normalized.append(trimmed);
		}
	}
	normalized.sort();
	return normalized.join(' ');
}

QDateTime SearchViews::lastViewed(const QString &site, const QStringList &tags) const
{
	return m_views.value(site).value(key(tags));
}

void SearchViews::setLastViewed(const QString &site, const QStringList &tags, const QDateTime &date)
{
	m_views[site].insert(key(tags), date);
	prune();
}

int SearchViews::count() const
{
	int count = 0;
	for (const auto &searches : m_views) {
		count += searches.count();
	}
	return count;
}

void SearchViews::prune()
{
	const int total = count();
	if (m_maxEntries <= 0 || total <= m_maxEntries) {
		return;
	}

	// Forget the searches that were viewed the longest time ago
	struct Entry
	{
		QDateTime date;
		QString site;
		QString search;
	};
	QList<Entry> entries;
	entries.reserve(total);
	for (auto site = m_views.constBegin(); site != m_views.constEnd(); ++site) {
		for (auto search = site.value().constBegin(); search != site.value().constEnd(); ++search) {
			entries.append({ search.value(), site.key(), search.key() });
		}
	}
	std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.date < b.date; });

	for (int i = 0; i < total - m_maxEntries; ++i) {
		auto site = m_views.find(entries[i].site);
		site->remove(entries[i].search);
		if (site->isEmpty()) {
			m_views.erase(site);
		}
	}
}
