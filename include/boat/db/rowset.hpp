// Andrew Naplavkov

#ifndef BOAT_DB_ROWSET_HPP
#define BOAT_DB_ROWSET_HPP

#include <boat/db/adapted/adapted.hpp>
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

    /// First cell; throws std::out_of_range when absent.
    variant const& value() const { return rows.at(0).at(0); }
};

namespace detail {

template <class T>
concept nested = std::is_aggregate_v<T> && !requires { kind<T>::value; } &&
                 !requires(variant& var, T& v) { read(var, v); } &&
                 !requires(variant& var, T& v) { write(var, v); };

template <class T, size_t I = 0>
void for_each_column(auto&& fn, std::string const& prefix = {})
{
    if constexpr (I < boost::pfr::tuple_size_v<T>) {
        using U = boost::pfr::tuple_element_t<I, T>;
        auto name = prefix;
        name += boost::pfr::get_name<I, T>();
        if constexpr (nested<U>)
            for_each_column<U>(fn, name + '_');
        else
            fn(std::move(name), std::type_identity<U>{});
        for_each_column<T, I + 1>(fn, prefix);
    }
}

template <class T>
void for_each_field(T& v, auto&& fn)
{
    if constexpr (nested<std::remove_cv_t<T>>)
        boost::pfr::for_each_field(
            v, [&](auto& field) { for_each_field(field, fn); });
    else
        fn(v);
}

}  // namespace detail

/// Columns must match the field count and order; scalars need one column.
template <class T>
constexpr auto view = std::views::transform([](range_of<variant> auto&& r) {
    T ret;
    auto it = std::ranges::begin(r);
    detail::for_each_field(ret, [&](auto& v) {
        check(it != std::ranges::end(r), "out of fields");
        read(*it++, v);
    });
    check(it == std::ranges::end(r), "out of fields");
    return ret;
});

/// Joins nested field names with underscores.
rowset to_rowset(std::ranges::input_range auto&& r)
{
    auto ret = rowset{};
    detail::for_each_column<std::ranges::range_value_t<decltype(r)>>(
        [&](auto name, auto) { ret.columns.push_back(std::move(name)); });
    for (auto&& item : r) {
        auto& row = ret.rows.emplace_back();
        detail::for_each_field(
            item, [&](auto& v) { write(row.emplace_back(), v); });
    }
    return ret;
}

}  // namespace boat::db

#endif  // BOAT_DB_ROWSET_HPP
