#include "models/history/search-views.h"
#include <QFile>
#include "catch.h"


TEST_CASE("SearchViews")
{
	const QString filename = "search-views-test.json";
	QFile::remove(filename);

	const QDateTime date1(QDate(2026, 1, 1), QTime(10, 0), Qt::UTC);
	const QDateTime date2(QDate(2026, 2, 1), QTime(10, 0), Qt::UTC);
	const QDateTime date3(QDate(2026, 3, 1), QTime(10, 0), Qt::UTC);

	SECTION("Key normalization")
	{
		REQUIRE(SearchViews::key({ "b", "a" }) == SearchViews::key({ "a", "b" }));
		REQUIRE(SearchViews::key({ "A", " b " }) == QString("a b"));
		REQUIRE(SearchViews::key({ "a", "a" }) == QString("a"));
		REQUIRE(SearchViews::key({ "a", "order:score" }) == QString("a"));
		REQUIRE(SearchViews::key({ "a", "sort:date" }) == QString("a"));
		REQUIRE(SearchViews::key({ "a", "rating:safe" }) == QString("a rating:safe"));
		REQUIRE(SearchViews::key({}) == QString());
	}

	SECTION("Unknown searches were never viewed")
	{
		SearchViews views(filename);
		REQUIRE(!views.lastViewed("site.com", { "a" }).isValid());
	}

	SECTION("Views are per site and per search")
	{
		SearchViews views(filename);
		views.setLastViewed("site1.com", { "a", "b" }, date1);
		views.setLastViewed("site2.com", { "a", "b" }, date2);

		REQUIRE(views.lastViewed("site1.com", { "b", "a" }) == date1);
		REQUIRE(views.lastViewed("site1.com", { "a", "b", "order:score" }) == date1);
		REQUIRE(views.lastViewed("site2.com", { "a", "b" }) == date2);
		REQUIRE(!views.lastViewed("site1.com", { "a" }).isValid());
		REQUIRE(views.count() == 2);

		views.setLastViewed("site1.com", { "a", "b" }, date3);
		REQUIRE(views.lastViewed("site1.com", { "a", "b" }) == date3);
		REQUIRE(views.count() == 2);
	}

	SECTION("Save and load")
	{
		SearchViews writer(filename);
		writer.setLastViewed("site1.com", { "a" }, date1);
		writer.setLastViewed("site2.com", { "b c" }, date2);
		REQUIRE(writer.save());

		SearchViews loader(filename);
		REQUIRE(loader.count() == 2);
		REQUIRE(loader.lastViewed("site1.com", { "a" }) == date1);
		REQUIRE(loader.lastViewed("site2.com", { "b c" }) == date2);
	}

	SECTION("Loading an invalid file keeps nothing")
	{
		QFile file(filename);
		REQUIRE(file.open(QFile::WriteOnly));
		file.write("not json");
		file.close();

		SearchViews views(filename);
		REQUIRE(!views.load());
		REQUIRE(views.count() == 0);
	}

	SECTION("The oldest views are forgotten past the maximum")
	{
		SearchViews views(filename, 2);
		views.setLastViewed("site.com", { "a" }, date2);
		views.setLastViewed("site.com", { "b" }, date1);
		views.setLastViewed("other.com", { "c" }, date3);

		REQUIRE(views.count() == 2);
		REQUIRE(!views.lastViewed("site.com", { "b" }).isValid());
		REQUIRE(views.lastViewed("site.com", { "a" }) == date2);
		REQUIRE(views.lastViewed("other.com", { "c" }) == date3);
	}

	QFile::remove(filename);
}
