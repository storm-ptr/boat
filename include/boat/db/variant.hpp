// Andrew Naplavkov

#ifndef BOAT_DB_VARIANT_HPP
#define BOAT_DB_VARIANT_HPP

#include <boat/blob.hpp>
#include <cstdint>
#include <optional>
#include <utility>

namespace boat::db {

using null = std::monostate;
using variant_base = std::variant<null, int64_t, double, std::string, blob>;

struct variant : variant_base {
    using variant_base::variant_base;
    explicit variant(std::string_view v) { emplace<std::string>(v); }
    explicit operator bool() const { return has_value(); }
    bool has_value() const { return !std::holds_alternative<null>(*this); }
    void reset() { emplace<null>(); }
};

template <std::convertible_to<variant_base> T>
void read(variant const& in, T& out)
{
    auto vis = overloaded{
        [&](null) { out = {}; },
        [&](std::convertible_to<T> auto& v) { out = static_cast<T>(v); },
        [](...) { throw std::bad_variant_access{}; }};
    std::visit(vis, in);
}

template <class T>
void read(variant const& in, std::optional<T>& out)
    requires requires { read(in, out.emplace()); }
{
    in ? read(in, out.emplace()) : out.reset();
}

void write(variant& out, std::convertible_to<variant_base> auto const& in)
{
    out = static_cast<variant>(in);
}

template <class T>
void write(variant& out, std::optional<T> const& in)
    requires requires { write(out, *in); }
{
    in ? write(out, *in) : out.reset();
}

template <class T>
T get(variant const& var)
    requires requires(T val) { read(var, val); }
{
    T ret;
    read(var, ret);
    return ret;
}

variant to_variant(auto const& val)
    requires requires(variant var) { write(var, val); }
{
    auto ret = variant{};
    write(ret, val);
    return ret;
}

template <class>
struct kind;

template <class T>
concept scalar = requires(T val, variant var) {
    kind<T>::value;
    read(std::as_const(var), val);
    write(var, std::as_const(val));
};

template <std::integral T>
struct kind<T> {
    static constexpr auto value = "int";
};

template <std::floating_point T>
struct kind<T> {
    static constexpr auto value = "float";
};

template <>
struct kind<std::string> {
    static constexpr auto value = "varchar";
};

template <>
struct kind<blob> {
    static constexpr auto value = "blob";
};

template <scalar T>
struct kind<std::optional<T>> : kind<T> {};

}  // namespace boat::db

#endif  // BOAT_DB_VARIANT_HPP
