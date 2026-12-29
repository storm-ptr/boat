// Andrew Naplavkov

#ifndef BOAT_GDAL_GIL_HPP
#define BOAT_GDAL_GIL_HPP

#include <array>
#include <boat/gdal/detail/utility.hpp>
#include <boat/gil.hpp>

namespace boat::gdal {

template <class T>
consteval GDALColorInterp as_color()
{
    // clang-format off
    return std::same_as<T, boost::gil::alpha_t>      ? GCI_AlphaBand
         : std::same_as<T, boost::gil::black_t>      ? GCI_BlackBand
         : std::same_as<T, boost::gil::blue_t>       ? GCI_BlueBand
         : std::same_as<T, boost::gil::cyan_t>       ? GCI_CyanBand
         : std::same_as<T, boost::gil::gray_color_t> ? GCI_GrayIndex
         : std::same_as<T, boost::gil::green_t>      ? GCI_GreenBand
         : std::same_as<T, boost::gil::magenta_t>    ? GCI_MagentaBand
         : std::same_as<T, boost::gil::red_t>        ? GCI_RedBand
         : std::same_as<T, boost::gil::yellow_t>     ? GCI_YellowBand
         : throw std::out_of_range("GDALColorInterp");
    // clang-format on
}

template <class Layout>
consteval auto as_colors()
{
    return []<class... Cs, class... Is>(
               boost::mp11::mp_list<Cs...>, boost::mp11::mp_list<Is...>) {
        auto ret = std::array<GDALColorInterp, sizeof...(Cs)>{};
        ((ret[Is::value] = as_color<Cs>()), ...);
        return ret;
    }(typename Layout::color_space_t{}, typename Layout::channel_mapping_t{});
}

template <class T>
std::vector<int> color_mapping(std::span<GDALColorInterp const> colors)
{
    auto ret = std::vector<int>{};
    for (auto c : as_colors<typename T::value_type::layout_t>()) {
        auto it = std::ranges::find(colors, c);
        boat::check(
            it != colors.end(),
            concat("color_mapping", GDALGetColorInterpretationName(c)));
        ret.push_back(int(it - colors.begin()));
    }
    return ret;
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_GIL_HPP
