#include <QScopedPointer>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include "custom-network-access-manager.h"
#include "models/existing-posts-checker.h"
#include "models/profile.h"
#include "models/site.h"
#include "catch.h"
#include "raii-helpers.h"
#include "source-helpers.h"


TEST_CASE("ExistingPostsChecker")
{
	const QString a(32, 'a');
	const QString b(32, 'b');
	const QString c(32, 'c');

	SECTION("Batches")
	{
		const QStringList md5s { a.toUpper(), "", "not-an-md5", " " + b + " ", a, c };

		REQUIRE(ExistingPostsChecker::batches(md5s, {}, 2) == QList<QStringList> { { a, b }, { c } });
		REQUIRE(ExistingPostsChecker::batches(md5s, { b }) == QList<QStringList> { { a, c } });
		REQUIRE(ExistingPostsChecker::batches({}).isEmpty());
	}

	SECTION("Check")
	{
		setupSource("Danbooru (2.0)");
		setupSite("Danbooru (2.0)", "danbooru.donmai.us");

		QSettings settings("tests/resources/sites/Danbooru (2.0)/danbooru.donmai.us/settings.ini", QSettings::IniFormat);
		settings.clear();
		settings.setValue("download/throttle_retry", 0);
		settings.setValue("download/throttle_page", 0);
		settings.setValue("sources/usedefault", false);
		settings.setValue("sources/source_1", "json");
		settings.sync();
		FileDeleter settingsDeleter(settings.fileName());

		const QScopedPointer<Profile> pProfile(makeProfile());
		auto *profile = pProfile.data();
		Site *site = profile->getSites().value("danbooru.donmai.us");
		REQUIRE(site != nullptr);
		site->setAutoLogin(false);

		ExistingPostsChecker checker(profile);
		QSignalSpy spy(&checker, &ExistingPostsChecker::found);

		// The source answers with the posts for "a" and "b", and one that was not asked for
		CustomNetworkAccessManager::NextFiles.enqueue("tests/resources/pages/danbooru.donmai.us/md5-search.json");
		checker.check(site, { a, b.toUpper(), c });
		REQUIRE(spy.wait());

		REQUIRE(spy.count() == 1);
		const QList<QVariant> args = spy.takeFirst();
		REQUIRE(args[0].toString() == QString("danbooru.donmai.us"));
		REQUIRE(args[1].value<QSet<QString>>() == QSet<QString> { a, b });

		REQUIRE(checker.exists("danbooru.donmai.us", a));
		REQUIRE(checker.exists("danbooru.donmai.us", b.toUpper()));
		REQUIRE(!checker.exists("danbooru.donmai.us", c));
		REQUIRE(!checker.exists("other.com", a));

		// Files already found are not searched again
		checker.check(site, { a, b });
		REQUIRE(!spy.wait(500));
		REQUIRE(CustomNetworkAccessManager::NextFiles.isEmpty());

		// Files not found are searched again, in case they were uploaded since
		CustomNetworkAccessManager::NextFiles.enqueue("404");
		checker.check(site, { a, c });
		REQUIRE(!spy.wait(1000));
		REQUIRE(CustomNetworkAccessManager::NextFiles.isEmpty());
	}

	SECTION("A search with no answer does not keep its files from being searched again")
	{
		setupSource("Danbooru (2.0)");
		setupSite("Danbooru (2.0)", "danbooru.donmai.us");

		// Only one API, so that cancelling a search makes it fail
		QSettings settings("tests/resources/sites/Danbooru (2.0)/danbooru.donmai.us/settings.ini", QSettings::IniFormat);
		settings.clear();
		settings.setValue("download/throttle_retry", 0);
		settings.setValue("download/throttle_page", 0);
		settings.setValue("sources/usedefault", false);
		settings.setValue("sources/source_1", "json");
		settings.setValue("sources/source_2", "");
		settings.setValue("sources/source_3", "");
		settings.setValue("sources/source_4", "");
		settings.sync();
		FileDeleter settingsDeleter(settings.fileName());

		const QScopedPointer<Profile> pProfile(makeProfile());
		auto *profile = pProfile.data();
		Site *site = profile->getSites().value("danbooru.donmai.us");
		REQUIRE(site != nullptr);
		site->setAutoLogin(false);

		ExistingPostsChecker checker(profile, nullptr, 200);
		QSignalSpy spy(&checker, &ExistingPostsChecker::found);

		// The source never answers
		CustomNetworkAccessManager::NextFiles.enqueue("hang");
		checker.check(site, { a, b });
		REQUIRE(!spy.wait(1000));
		REQUIRE(CustomNetworkAccessManager::NextFiles.isEmpty());

		// The same files are searched again, and found
		CustomNetworkAccessManager::NextFiles.enqueue("tests/resources/pages/danbooru.donmai.us/md5-search.json");
		checker.check(site, { a, b });
		REQUIRE(spy.wait(5000));
		REQUIRE(CustomNetworkAccessManager::NextFiles.isEmpty());
		REQUIRE(spy.takeFirst()[1].value<QSet<QString>>() == QSet<QString> { a, b });
	}
}
