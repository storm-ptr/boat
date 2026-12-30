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

struct key {
    int n;
    friend bool operator==(key, key) = default;
};

template <>
struct boat::db::kind<key> : boat::db::kind<int> {};

void read(boat::db::variant const& v, key& k)
{
    BOOST_CHECK(v.has_value());
    read(v, k.n);
}

void write(boat::db::variant& v, key k)
{
    write(v, k.n);
}

struct point {
    double x;
    double y;
    friend bool operator==(point, point) = default;
};

struct edge {
    std::optional<key> id;
    std::optional<point> from;
    point to;
    friend bool operator==(edge const&, edge const&) = default;
};

BOOST_AUTO_TEST_CASE(db_nested)
{
    using namespace boat::db;
    auto names = {"id", "from_x", "from_y", "to_x", "to_y"};
    auto cols = to_table<edge>().columns;
    BOOST_CHECK(std::ranges::equal(cols, names, {}, &column::column_name));
    auto rs = to_rowset(std::vector<edge>{});
    BOOST_CHECK(std::ranges::equal(rs.columns, names));
    auto src =
        std::array{edge{{}, point{0, 3}, {4, 5}}, edge{key{2}, {}, {6, 7}}};
    rs = to_rowset(src);
    BOOST_REQUIRE((rs.rows.at(1) == row{2, null{}, null{}, 6., 7.}));
    auto edges = rs | view<edge>;
    BOOST_CHECK(std::ranges::equal(edges, src));
    rs.rows[0][2].reset();
    rs.rows[1][2] = 5.;
    BOOST_CHECK(edges[0].from == point{});
    BOOST_CHECK((edges[1].from == point{0, 5}));
    rs.rows[0].emplace_back();
    BOOST_CHECK_THROW(edges[0], std::runtime_error);
    rs.rows[0].resize(2);
    BOOST_CHECK_THROW(edges[0], std::runtime_error);
    rs.rows[0][0] = boat::blob{};
    BOOST_CHECK_THROW(edges[0], std::bad_variant_access);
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
