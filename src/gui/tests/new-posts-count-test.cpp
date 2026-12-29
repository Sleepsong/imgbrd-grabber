#include "tabs/search-tab.h"
#include "catch.h"


TEST_CASE("SearchTab new posts count")
{
	SECTION("No new posts")
	{
		REQUIRE(SearchTab::newPostsCountText(0, false) == QString());
		REQUIRE(SearchTab::newPostsCountText(0, true) == QString());
	}

	SECTION("Exact count")
	{
		REQUIRE(SearchTab::newPostsCountText(1, false) == QString("1"));
		REQUIRE(SearchTab::newPostsCountText(20, false) == QString("20"));
	}

	SECTION("More posts might be on the next page")
	{
		REQUIRE(SearchTab::newPostsCountText(10, true) == QString("10+"));
		REQUIRE(SearchTab::newPostsCountText(20, true) == QString("20+"));
	}

	SECTION("Capped at 20")
	{
		REQUIRE(SearchTab::newPostsCountText(21, false) == QString("20+"));
		REQUIRE(SearchTab::newPostsCountText(100, true) == QString("20+"));
		REQUIRE(SearchTab::newPostsCountText(6, false, 5) == QString("5+"));
	}
}
