// Andrew Naplavkov

#include <boat/db/query.hpp>
#include <boost/test/unit_test.hpp>
#include "data.hpp"

BOOST_AUTO_TEST_CASE(db)
{
    auto objs = get_objects();
    auto rs = boat::db::to_rowset(objs);
    BOOST_CHECK(std::ranges::equal(
        objs, rs | boat::db::view<udt>, BOAT_LIFT(boost::pfr::eq_fields)));
    auto locale = std::locale{"en_US.UTF-8"};
    auto global_scope = scoped_revoke{&std::locale::global, locale};
    auto cout_scope = scoped_revoke{
        std::bind_front(&decltype(std::cout)::imbue, &std::cout), locale};
    std::cout << std::fixed << std::setprecision(2) << rs << "\n";
}

struct edge {
    struct point {
        int x;
        int y;
    };

    int id;
    point from;
    point to;
};

BOOST_AUTO_TEST_CASE(db_nested)
{
    using namespace boat::db;
    auto names = {"id", "from_x", "from_y", "to_x", "to_y"};
    auto tbl = to_table<edge>();
    BOOST_CHECK(
        std::ranges::equal(tbl.columns, names, {}, &column::column_name));
    auto rs = to_rowset(std::vector<edge>{});
    BOOST_CHECK(std::ranges::equal(rs.columns, names));
    rs = to_rowset(std::array{edge{1, {2, 3}, {4, 5}}});
    BOOST_CHECK_EQUAL((rs | view<edge>)[0].to.y, 5);
}

BOOST_AUTO_TEST_CASE(db_query_identifier)
{
    auto qry = boat::db::query{boat::db::id{R"(a"b)"}};
    BOOST_CHECK_EQUAL(qry.text('"', "?"), R"("a""b")");
}

BOOST_AUTO_TEST_CASE(db_time_point_precision)
{
    using time_point = std::chrono::utc_time<std::chrono::microseconds>;
    for (auto str :
         {"2004-10-19 10:23:54",
          "2004-10-19 10:23:54.12",
          "2004-10-19 10:23:54.000249"}) {
        auto timestamp = boat::db::get<time_point>(str);
        auto var = boat::db::to_variant(timestamp);
        BOOST_CHECK_EQUAL(std::get<std::string>(var), str);
    }
}

BOOST_AUTO_TEST_CASE(db_query_string_literal)
{
    auto qry =
        boat::db::query{boat::db::variant{std::string{R"(O'Brien\map.tif)"}}};
    BOOST_CHECK_EQUAL(qry.text('"', {}), R"('O''Brien\map.tif')");
    BOOST_CHECK_EQUAL(qry.text('"', "?"), "?");
}
