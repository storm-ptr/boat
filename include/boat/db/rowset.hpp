// Andrew Naplavkov

#ifndef BOAT_DB_ROWSET_HPP
#define BOAT_DB_ROWSET_HPP

#include <boat/db/adapted/adapted.hpp>
#include <boat/detail/string.hpp>
#include <boost/pfr/core.hpp>
#include <boost/pfr/core_name.hpp>
#include <vector>

namespace boat::db {

using row = std::vector<variant>;

struct rowset {
    std::vector<std::string> columns;
    std::vector<row> rows;

    bool empty() const { return rows.empty(); }
    auto begin() const { return rows.begin(); }
    auto end() const { return rows.end(); }
    variant const& value() const { return rows.at(0).at(0); }
};

namespace detail {

template <class T, size_t I = 0>
void for_each_column(auto&& fn, std::string const& name = {})
{
    if constexpr (scalar<T>)
        fn(name, db::kind<T>::value);
    else if constexpr (specialized<T, std::optional>)
        for_each_column<typename T::value_type>(fn, name);
    else if constexpr (I < boost::pfr::tuple_size_v<T>) {
        for_each_column<boost::pfr::tuple_element_t<I, T>>(
            fn,
            concat(
                name, (name.empty() ? "" : "_"), boost::pfr::get_name<I, T>()));
        for_each_column<T, I + 1>(fn, name);
    }
}

template <class T>
bool read_row(auto& it, auto end, T& out)
{
    if constexpr (scalar<T>) {
        check(it != end, "out of fields");
        variant const& var = *it;
        read(var, out);
        auto ret = var.has_value();
        ++it;
        return ret;
    }
    else if constexpr (specialized<T, std::optional>) {
        if (!read_row(it, end, out.emplace()))
            out.reset();
        return out.has_value();
    }
    else {
        auto ret = false;
        boost::pfr::for_each_field(
            out, [&](auto& v) { ret |= read_row(it, end, v); });
        return ret;
    }
}

template <class T, size_t I = 0>
void write_row(T const* in, row& out)
{
    if constexpr (scalar<T>)
        out.push_back(in ? to_variant(*in) : variant{});
    else if constexpr (specialized<T, std::optional>)
        write_row(in && *in ? &**in : nullptr, out);
    else if constexpr (I < boost::pfr::tuple_size_v<T>) {
        write_row(in ? &boost::pfr::get<I>(*in) : nullptr, out);
        write_row<T, I + 1>(in, out);
    }
}

}  // namespace detail

/// An optional is empty if all its columns are NULL.
template <class T>
constexpr auto view = std::views::transform([](range_of<variant> auto&& r) {
    T ret;
    auto it = std::ranges::begin(r);
    detail::read_row(it, std::ranges::end(r), ret);
    check(it == std::ranges::end(r), "out of fields");
    return ret;
});

/// Joins nested field names with underscores.
rowset to_rowset(std::ranges::input_range auto&& r)
{
    auto ret = rowset{};
    detail::for_each_column<std::ranges::range_value_t<decltype(r)>>(
        [&](auto& name, auto) { ret.columns.push_back(name); });
    for (auto&& v : r)
        detail::write_row(&v, ret.rows.emplace_back());
    return ret;
}

}  // namespace boat::db

#endif  // BOAT_DB_ROWSET_HPP
