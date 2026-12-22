#pragma once
#include <array>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>

// Logistics indicators for a single cohort of orders.
// Monetary inputs are converted to kopecks before any arithmetic.
namespace TaskVariant {
using Int = std::int64_t;
constexpr Int maxOrders = 1000000;
constexpr Int maxMoney = 1000000000000LL; // 10 billion RUB

struct Input {
    Int orders{}, delivered{}, otif{};
    Int transport{}, warehouse{}, other{}, revenue{};
    std::string error;
};

struct Output {
    Int total{}, pending{}, missed{};
    Int deliveryPct{}, otifPct{}, costPct{}; // hundredths of a percent
    Int unitCost{}; // kopecks
    bool hasUnitCost{};
};

namespace detail {
class Reader {
    std::string_view s;
    void space() { s.remove_prefix(s.find_first_not_of(" \t\r\n") == s.npos
        ? s.size() : s.find_first_not_of(" \t\r\n")); }
    bool digit() const { return !s.empty() && s[0] >= '0' && s[0] <= '9'; }
public:
    explicit Reader(std::string_view text) : s(text) {}
    bool take(char c) {
        space();
        if (s.empty() || s.front() != c) return false;
        s.remove_prefix(1);
        return true;
    }
    bool end() { space(); return s.empty(); }
    std::string_view key() {
        if (!take('"')) return {};
        auto n = s.find('"');
        if (n == s.npos) return {};
        auto k = s.substr(0, n);
        s.remove_prefix(n + 1);
        return k;
    }
    // Only unsigned decimal literals. No exponents or numeric strings.
    bool number(Int& value, bool money) {
        space();
        if (!digit()) return false;
        bool zero = s.front() == '0';
        value = 0;
        do {
            if (value > maxMoney / 100) return false;
            value = value * 10 + (s.front() - '0');
            s.remove_prefix(1);
            if (zero && digit()) return false;
        } while (digit());
        if (!money) return true;
        value *= 100;
        if (!s.empty() && s.front() == '.') {
            s.remove_prefix(1);
            if (!digit()) return false;
            for (int scale : {10, 1}) {
                if (!digit()) break;
                value += (s.front() - '0') * scale;
                s.remove_prefix(1);
            }
            if (digit()) return false;
        }
        return true;
    }
};
} // namespace detail

inline Input parse(const std::string& body) {
    Input in;
    detail::Reader r(body);
    constexpr std::array<std::string_view,7> keys = {
        "orders","delivered","otif","transport","warehouse","other","revenue"
    };
    Int* fields[] = {&in.orders, &in.delivered, &in.otif, &in.transport,
                     &in.warehouse, &in.other, &in.revenue};
    bool seen[7]{};
    auto fail = [&](std::string message) { in.error = message; return in; };
    if (!r.take('{')) return fail("Expected JSON object");
    if (!r.take('}')) {
        do {
            auto k = r.key();
            if (k.empty() || !r.take(':')) return fail("Invalid field syntax");
            size_t i = 0;
            while (i < keys.size() && k != keys[i]) ++i;
            if (i == keys.size()) return fail("Unknown field");
            if (seen[i]) return fail("Duplicate: " + std::string(k));
            seen[i] = true;
            if (!r.number(*fields[i], i >= 3))
                return fail("Invalid number: " + std::string(k));
        } while (r.take(','));
        if (!r.take('}')) return fail("Expected comma or closing brace");
    }
    if (!r.end()) return fail("Trailing data");
    for (size_t i = 0; i < keys.size(); ++i)
        if (!seen[i]) return fail("Missing: " + std::string(keys[i]));
    return in;
}

inline std::string validate(const Input& x) {
    if (!x.error.empty()) return x.error;
    if (x.orders < 1 || x.orders > maxOrders) return "orders outside 1..1000000";
    if (x.delivered < 0 || x.delivered > x.orders) return "Invalid delivered count";
    if (x.otif < 0 || x.otif > x.delivered) return "Invalid otif count";
    for (auto v : {x.transport, x.warehouse, x.other})
        if (v < 0 || v > maxMoney) return "Cost outside allowed range";
    if (x.revenue <= 0 || x.revenue > maxMoney) return "Invalid revenue";
    return {};
}

// Nonnegative inputs, round halves up. Call after validate().
inline Int rounded(Int a, Int b) { return (a + b / 2) / b; }

inline Output calculate(const Input& x) {
    Output y;
    y.total = x.transport + x.warehouse + x.other;
    y.pending = x.orders - x.delivered;
    y.missed = x.delivered - x.otif;
    y.deliveryPct = rounded(x.delivered * 10000, x.orders);
    y.otifPct = rounded(x.otif * 10000, x.orders);
    y.costPct = rounded(y.total * 10000, x.revenue);
    y.hasUnitCost = x.delivered > 0;
    if (y.hasUnitCost) y.unitCost = rounded(y.total, x.delivered);
    return y;
}

inline std::string decimal(Int v) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << v / 100 << '.' << std::setfill('0') << std::setw(2) << v % 100;
    return s.str();
}

inline std::string to_json(const Output& y) {
    return R"({"total_cost":)" + decimal(y.total)
        + R"(,"undelivered":)" + std::to_string(y.pending)
        + R"(,"delivered_not_otif":)" + std::to_string(y.missed)
        + R"(,"delivery_pct":)" + decimal(y.deliveryPct)
        + R"(,"otif_pct":)" + decimal(y.otifPct)
        + R"(,"cost_pct":)" + decimal(y.costPct)
        + R"(,"cost_per_delivery":)"
        + (y.hasUnitCost ? decimal(y.unitCost) : "null") + "}";
}
} // namespace TaskVariant
