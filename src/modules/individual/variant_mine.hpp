#pragma once
#include <array>
#include <vector>
#include <utility>
#include <algorithm>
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

inline Input readPeriod(detail::Reader& r) {
    Input in;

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

    for (size_t i = 0; i < keys.size(); ++i)
        if (!seen[i]) return fail("Missing: " + std::string(keys[i]));
    return in;
}

inline Input parse(const std::string& body) {
    detail::Reader r(body);
    Input period = readPeriod(r);
    if (period.error.empty() && !r.end()) period.error = "Trailing data";
    return period;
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
    if (v < 0) return "-" + decimal(-v);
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

// A comparison uses consecutive, non-overlapping periods in chronological order.
// All rates below use basis points: 95.00 percent is stored as 9500.
constexpr std::size_t minPeriods = 2;
constexpr std::size_t maxPeriods = 12;
constexpr Int percentScale = 10000;
constexpr Int defaultOtif = 9500;
constexpr Int defaultCost = 1000;

struct Targets {
    Int minOtif = defaultOtif;
    Int maxCost = defaultCost;
};

struct Series {
    Targets targets;
    std::vector<Input> periods;
    std::string error;
};

struct Assessment {
    Int extraOrders{};      // number of additional OTIF orders needed
    Int costExcess{};       // kopecks above the budget
    Int costBudget{};       // maximum acceptable spend
    Int requiredOrders{};
    bool serviceMet{};
    bool budgetMet{};
};

struct Change {
    Int deliveryPoints{};
    Int otifPoints{};
    Int costPoints{};
    Int unitDifference{};
    bool comparable{};
};

struct PeriodReport {
    Output metrics;
    Assessment goals;
};

struct Comparison {
    std::vector<PeriodReport> reports;
    Input totals;
    PeriodReport combined;
    Change change;
    std::size_t bestIndex{};
    std::size_t compliant{};
};

inline std::string periodError(std::size_t index, const std::string& reason) {
    return "Period " + std::to_string(index + 1) + ": " + reason;
}

inline std::string readPeriods(detail::Reader& reader, Series& series) {
    if (!reader.take('[')) return "Expected array of periods";
    if (reader.take(']')) return {};
    do {
        if (series.periods.size() == maxPeriods) return "At most 12 periods";
        Input period = readPeriod(reader);
        if (!period.error.empty())
            return periodError(series.periods.size(), period.error);
        series.periods.push_back(std::move(period));
    } while (reader.take(','));
    if (!reader.take(']')) return "Expected closing bracket";
    return {};
}

inline Series parseSeries(const std::string& body) {
    detail::Reader reader(body);
    Series series;
    bool seenPeriods = false;
    bool seenService = false;
    bool seenCost = false;
    auto fail = [&](const std::string& why) {
        series.error = why;
        return series;
    };
    if (!reader.take('{')) return fail("Expected comparison object");
    if (!reader.take('}')) {
        do {
            auto key = reader.key();
            if (!reader.take(':')) return fail("Expected colon");
            if (key == "periods") {
                if (seenPeriods) return fail("Duplicate: periods");
                seenPeriods = true;
                auto reason = readPeriods(reader, series);
                if (!reason.empty()) return fail(reason);
            } else if (key == "target_otif") {
                if (seenService) return fail("Duplicate: target_otif");
                seenService = true;
                if (!reader.number(series.targets.minOtif, true))
                    return fail("Invalid target_otif");
            } else if (key == "max_cost_pct") {
                if (seenCost) return fail("Duplicate: max_cost_pct");
                seenCost = true;
                if (!reader.number(series.targets.maxCost, true))
                    return fail("Invalid max_cost_pct");
            } else {
                return fail("Unknown comparison field");
            }
        } while (reader.take(','));
        if (!reader.take('}')) return fail("Expected closing brace");
    }
    if (!reader.end()) return fail("Trailing data");
    if (!seenPeriods) return fail("Missing: periods");
    return series;
}

inline std::string validateSeries(const Series& series) {
    if (!series.error.empty()) return series.error;
    if (series.periods.size() < minPeriods || series.periods.size() > maxPeriods)
        return "Expected 2..12 periods";
    const auto& t = series.targets;
    if (t.minOtif < 0 || t.minOtif > percentScale)
        return "target_otif outside 0..100";
    if (t.maxCost < 0 || t.maxCost > percentScale)
        return "max_cost_pct outside 0..100";
    for (std::size_t i = 0; i < series.periods.size(); ++i) {
        auto error = validate(series.periods[i]);
        if (!error.empty()) return periodError(i, error);
    }
    return {};
}

// Sum raw quantities first. Averaging the percentages of periods of
// unequal size would give each order a different weight.
inline void accumulatePeriod(Input& sum, const Input& p) {
    sum.orders += p.orders;
    sum.delivered += p.delivered;
    sum.otif += p.otif;
    sum.transport += p.transport;
    sum.warehouse += p.warehouse;
    sum.other += p.other;
    sum.revenue += p.revenue;
}

inline Assessment assess(const Input& p, const Output& y, const Targets& t) {
    Assessment a;
    // Round the minimum UP to whole orders, the budget DOWN to kopecks.
    // Avoid decisions based on the displayed, rounded rates.
    a.requiredOrders = (p.orders * t.minOtif + percentScale - 1) / percentScale;
    a.costBudget = p.revenue * t.maxCost / percentScale;
    a.extraOrders = std::max<Int>(0, a.requiredOrders - p.otif);
    a.costExcess = std::max<Int>(0, y.total - a.costBudget);
    a.serviceMet = a.extraOrders == 0;
    a.budgetMet = a.costExcess == 0;
    return a;
}

inline PeriodReport evaluatePeriod(const Input& p, const Targets& t) {
    PeriodReport report;
    report.metrics = calculate(p);
    report.goals = assess(p, report.metrics, t);
    return report;
}

inline Change compareEnds(const Output& first, const Output& last) {
    Change delta;
    delta.deliveryPoints = last.deliveryPct - first.deliveryPct;
    delta.otifPoints = last.otifPct - first.otifPct;
    delta.costPoints = last.costPct - first.costPct;
    delta.comparable = first.hasUnitCost && last.hasUnitCost;
    if (delta.comparable)
        delta.unitDifference = last.unitCost - first.unitCost;
    return delta;
}

// First compare OTIF, then the share of costs, at displayed precision.
// A full tie keeps the earlier period.
inline bool precedes(const Output& candidate, const Output& incumbent) {
    if (candidate.otifPct != incumbent.otifPct)
        return candidate.otifPct > incumbent.otifPct;
    return candidate.costPct < incumbent.costPct;
}

// Precondition: validateSeries(series) returned an empty string.
// The largest scaled numerator is 12 * 3 * 10^12 * 10^4 < INT64_MAX.
inline Comparison comparePeriods(const Series& series) {
    Comparison result;
    result.reports.reserve(series.periods.size());
    for (const Input& p : series.periods) {
        accumulatePeriod(result.totals, p);
        auto report = evaluatePeriod(p, series.targets);
        if (report.goals.serviceMet && report.goals.budgetMet)
            ++result.compliant;
        result.reports.push_back(report);
        if (precedes(report.metrics, result.reports[result.bestIndex].metrics))
            result.bestIndex = result.reports.size() - 1;
    }
    result.combined = evaluatePeriod(result.totals, series.targets);
    result.change = compareEnds(result.reports.front().metrics,
                                result.reports.back().metrics);
    return result;
}

inline std::string goalsJson(const Assessment& a) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::boolalpha
      << R"({"service_met":)" << a.serviceMet
      << R"(,"budget_met":)" << a.budgetMet
      << R"(,"required_otif":)" << a.requiredOrders
      << R"(,"additional_otif":)" << a.extraOrders
      << R"(,"cost_budget":)" << decimal(a.costBudget)
      << R"(,"over_budget":)" << decimal(a.costExcess) << "}";
    return s.str();
}

inline std::string reportJson(const PeriodReport& r) {
    return R"({"metrics":)" + to_json(r.metrics)
         + R"(,"goals":)" + goalsJson(r.goals) + "}";
}

inline std::string changeJson(const Change& c) {
    return R"({"delivery_pp":)" + decimal(c.deliveryPoints)
         + R"(,"otif_pp":)" + decimal(c.otifPoints)
         + R"(,"cost_pp":)" + decimal(c.costPoints)
         + R"(,"unit_cost_change":)"
         + (c.comparable ? decimal(c.unitDifference) : "null") + "}";
}

inline std::string to_json(const Comparison& result) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << R"({"best_period":)" << result.bestIndex + 1
      << R"(,"periods_meeting_targets":)" << result.compliant
      << R"(,"orders":)" << result.totals.orders
      << R"(,"delivered":)" << result.totals.delivered
      << R"(,"otif":)" << result.totals.otif
      << R"(,"first_to_last":)" << changeJson(result.change)
      << R"(,"combined":)" << reportJson(result.combined)
      << R"(,"periods":[)";
    for (std::size_t i = 0; i < result.reports.size(); ++i) {
        if (i) s << ',';
        s << reportJson(result.reports[i]);
    }
    s << "]}";
    return s.str();
}
} // namespace TaskVariant
