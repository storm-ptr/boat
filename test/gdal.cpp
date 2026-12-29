// Andrew Naplavkov

#include <boat/detail/address.hpp>
#include <boat/gdal/catalog.hpp>
#include <boat/slippy.hpp>
#include <boost/qvm/mat_operations.hpp>
#include <boost/test/unit_test.hpp>
#include "data.hpp"

constexpr auto mat = boat::geometry::matrix{{{2, 1, 3}, {4, -2, 5}, {0, 0, 1}}};

BOOST_AUTO_TEST_CASE(gdal_create_copy)
{
    using namespace boat::gdal;
    using namespace boost::gil;
    auto img = rgba8_image_t{3, 2, rgba8_pixel_t{1, 2, 3, 4}};
    view(img)(2, 1)[3] = 0;
    create_copy("drop.png", "PNG", const_view(img), mat, {.epsg = 4326});
    auto ds = open("drop.png");
    auto rast = get_raster(ds.get());
    BOOST_CHECK(rast.affine == mat && rast.crs.epsg == 4326);
    BOOST_CHECK(get<rgba8_image_t>(read(ds.get(), rast, {})) == img);
}

BOOST_AUTO_TEST_CASE(gdal_date_time)
{
    namespace sc = std::chrono;
    auto fd = boat::unique_ptr<void, OGR_FD_Release>{OGR_FD_Create("")};
    OGR_FD_Reference(fd.get());
    auto fld = boat::unique_ptr<void, OGR_Fld_Destroy>{
        OGR_Fld_Create("timestamp", OFTDateTime)};
    OGR_FD_AddFieldDefn(fd.get(), fld.get());
    auto feat = boat::gdal::feature_ptr{OGR_F_Create(fd.get())};
    OGR_F_SetFieldDateTimeEx(
        feat.get(), 0, 2004, 10, 19, 13, 23, 54, OGR_TZFLAG_UTC + 12);
    auto expected = sc::sys_days{sc::year{2004} / 10 / 19} + sc::hours{10} +
                    sc::minutes{23} + sc::seconds{54};
    BOOST_CHECK(boat::gdal::fields::get_date_time(feat.get(), 0) == expected);
}

BOOST_AUTO_TEST_CASE(gdal_field_case)
{
    using namespace boat::gdal;
    auto ds = open(R"({"type":"Feature","geometry":null,
                      "properties":{"Name":"a","name":2}})");
    auto lyr = GDALDatasetGetLayer(ds.get(), 0);
    auto rs = select(lyr, fields::make(lyr, {"name", "Name"}), 1);
    auto expected = boat::db::row{2, "a"};
    BOOST_CHECK(rs.rows.at(0) == expected);
}

BOOST_AUTO_TEST_CASE(gdal_source)
{
    auto cat = boat::gdal::catalog{};
    cat.dataset = boat::gdal::open(
        R"(wms:https://gibs.earthdata.nasa.gov/twms/epsg4326/best/twms.cgi?request=GetTileService)");
    auto sources = cat.sources();
    BOOST_CHECK(!sources.empty());
    for (auto& src : sources | std::views::take(2)) {
        std::cout << src.source_name << "\n";
        auto sub = boat::gdal::catalog{};
        sub.dataset = boat::gdal::open(src.address.data());
        auto lyrs = sub.layers();
        BOOST_CHECK(!lyrs.empty());
        for (auto& lyr : lyrs) {
            BOOST_CHECK(lyr.raster);
            std::cout << sub.get_raster(lyr) << "\n";
        }
    }
}

BOOST_AUTO_TEST_CASE(gdal_vector)
{
    std::pair<std::string, std::string> tests[] = {
        {"", "MEM"},
        {"./drop.gdal_vector.gpkg", "GPKG"},
        {"./drop.gdal_vector.sqlite", "SQLite"},
        {boat::config::mssql_gdal_address(), ""},
        {boat::config::postgres_gdal_address, ""}

        // OFTDateTime is created without ms
        // {boat::config::mysql_gdal_address, ""},
    };
    for (auto& [path, driver] : tests) {
        if (path.empty() && driver.empty())
            continue;
        auto cat = boat::gdal::catalog{};
        if (driver.empty())
            cat.dataset = boat::gdal::open(path.data(), true);
        else
            cat.dataset = boat::gdal::create(path.data(), driver.data());
        check(cat);
    }
}

BOOST_AUTO_TEST_CASE(gdal_raster)
{
    auto cat1 = boat::slippy::catalog{};
    cat1.url = "http://basemaps.cartocdn.com/light_all/{z}/{x}/{y}.png";
    cat1.zmax = 2;
    auto rast1 = cat1.get_raster(cat1.layers().at(0));

    auto tiles = boat::tile::all(rast1.extent, cat1.zmax) |
                 std::ranges::to<std::vector>();
    BOOST_CHECK(!tiles.empty());
    auto img1 = cat1.read(rast1, tiles) | std::ranges::to<std::map>();
    BOOST_CHECK_EQUAL(img1.size(), tiles.size());

    std::pair<char const*, char const*> tests[] = {
        {"./drop.gdal_raster.tif", "GTiff"},
        {"./drop.gdal_raster.gpkg", "GPKG"}};
    for (auto& [path, driver] : tests) {
        auto cat2 = boat::gdal::catalog{};
        cat2.dataset = boat::gdal::create(path, driver, rast1);
        auto rast2 = cat2.get_raster(cat2.layers().at(0));

        for (auto& [tile, img] : img1)
            cat2.write(rast2, tile.rect(rast2.extent), const_view(img));
        auto img2 = cat2.read(rast2, tiles) | std::ranges::to<std::map>();
        BOOST_CHECK(img1 == img2);
    }
}

BOOST_AUTO_TEST_CASE(gdal_image_io)
{
    using namespace boat::gdal;
    using namespace boost::gil;
    auto src = rgb8_image_t{4, 4};
    for (int i{}; i < std::ssize(view(src)); ++i)
        view(src)[i] = rgb8_pixel_t(1 + i, 21 + i, 41 + i);
    auto rast = boat::db::raster{
        .bands{{"red", "byte"}, {"green", "byte"}, {"blue", "byte"}},
        .extent{4, 4},
        .affine = mat,
        .crs = {.epsg = 4326}};
    auto ds = create("", "MEM", rast);
    auto full = boat::geometry::raster::box{{0, 0}, rast.extent};
    auto check = [&](auto img, int margin) {
        auto v = view(img);
        auto n = 4 - 2 * margin;
        auto crop = subimage_view(v, margin, margin, n, n);
        auto window = boat::geometry::raster::box{
            {margin, margin}, {margin + n, margin + n}};
        auto color = rgb8_pixel_t{201, 202, 203};
        fill_pixels(v, color);
        copy_pixels(subimage_view(const_view(src), margin, margin, n, n), crop);
        auto want = rgb8_image_t{img};
        auto dst = rgb8_image_t{4, 4, color};
        image_io(ds.get(), GF_Write, full, const_view(dst));
        image_io(ds.get(), GF_Write, window, crop);
        image_io(ds.get(), GF_Read, full, view(dst));
        fill_pixels(v, color);
        image_io(ds.get(), GF_Write, full, const_view(src));
        image_io(ds.get(), GF_Read, window, crop);
        BOOST_CHECK(dst == want);
        BOOST_CHECK(img == want);
    };
    for (size_t alignment : {0, 16})
        for (int margin : {0, 1}) {
            check(rgb8_image_t{4, 4, alignment}, margin);
            check(rgb8_planar_image_t{4, 4, alignment}, margin);
        }
}

BOOST_AUTO_TEST_CASE(gdal_raster_edge_tiles)
{
    boat::geometry::raster::point extents[] = {
        {512, 512}, {513, 513}, {515, 515}, {513, 1}, {1, 515}, {1, 1}};
    for (auto ext : extents) {
        auto cat = boat::gdal::catalog{};
        auto rast = boat::db::raster{
            .bands{{"gray", "byte"}},
            .extent = ext,
            .affine = mat,
            .crs = {.epsg = 4326}};
        cat.dataset = boat::gdal::create("", "MEM", rast);
        BOOST_CHECK(cat.get_raster({}).affine == rast.affine);
        BOOST_REQUIRE_EQUAL(
            GDALFillRaster(GDALGetRasterBand(cat.dataset.get(), 1), 29, 0),
            CE_None);
        for (int z = 0; z <= boat::tile::zmax(ext); ++z) {
            auto tiles =
                boat::tile::all(ext, z) | std::ranges::to<std::vector>();
            auto images = cat.read(rast, tiles) | std::ranges::to<std::map>();
            BOOST_REQUIRE_EQUAL(images.size(), tiles.size());
            for (auto& [t, img] : images) {
                auto [x, y, w, h] = boat::geometry::xywh(t.rect(ext));
                auto scale = boat::tile::scale(ext, z);
                BOOST_REQUIRE_EQUAL(img.width(), std::ceil(double(w) / scale));
                BOOST_REQUIRE_EQUAL(img.height(), std::ceil(double(h) / scale));
                auto [a] = t.affine(ext);
                BOOST_CHECK_EQUAL(a[0][2], x);
                BOOST_CHECK_EQUAL(a[1][2], y);
                BOOST_CHECK_SMALL(
                    a[0][2] + a[0][0] * img.width() - (x + w), 1e-10);
                BOOST_CHECK_SMALL(
                    a[1][2] + a[1][1] * img.height() - (y + h), 1e-10);
                auto v = const_view(get<boost::gil::gray8_image_t>(img));
                BOOST_CHECK_EQUAL(v(0, 0)[0], 29);
                BOOST_CHECK_EQUAL(v(v.width() - 1, v.height() - 1)[0], 29);
            }
        }
    }
}
