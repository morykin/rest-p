#include "../src/modules/individual/variant_mine.hpp"
#include <stdexcept>
#include <fstream>
#include <iostream>
#include <iterator>

namespace cli {
using namespace TaskVariant;

// A line-oriented input path lets the prototype run without the server.
std::string prompt(const std::string& label) {
    std::cout << label << ": ";
    std::string text;
    if (!std::getline(std::cin, text))
        throw std::runtime_error("Input ended before the last field");
    return text;
}

Int askNumber(const std::string& label, Int low, Int high, bool money) {
    for (;;) {
        const auto text = prompt(label);
        detail::Reader reader(text);
        Int value = 0;
        if (reader.number(value, money) && reader.end()
            && value >= low && value <= high) return value;
        std::cerr << "Enter a value between "
                  << (money ? decimal(low) : std::to_string(low)) << " and "
                  << (money ? decimal(high) : std::to_string(high)) << "\n";
    }
}

Input askPeriod(std::size_t index) {
    std::cout << "\nPeriod " << index + 1 << "\n";
    Input p;
    p.orders = askNumber("Orders", 1, maxOrders, false);
    p.delivered = askNumber("Delivered", 0, p.orders, false);
    p.otif = askNumber("On time and in full", 0, p.delivered, false);
    p.transport = askNumber("Transport (RUB)", 0, maxMoney, true);
    p.warehouse = askNumber("Warehouse (RUB)", 0, maxMoney, true);
    p.other = askNumber("Other (RUB)", 0, maxMoney, true);
    p.revenue = askNumber("Revenue (RUB)", 1, maxMoney, true);
    return p;
}

Series interactive() {
    Series data;
    auto count = askNumber("Number of periods", 1, maxPeriods, false);
    data.targets.minOtif = askNumber("Minimum OTIF (%)", 0, percentScale, true);
    data.targets.maxCost = askNumber("Maximum cost share (%)", 0, percentScale, true);
    for (Int i = 0; i < count; ++i)
        data.periods.push_back(askPeriod(i));
    return data;
}

Series load(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    std::string body((std::istreambuf_iterator<char>(file)), {});
    auto data = parseSeries(body);
    auto error = validateSeries(data);
    if (!error.empty()) throw std::runtime_error(error);
    return data;
}

void printPeriod(const std::string& label, const PeriodReport& r) {
    const auto& y = r.metrics;
    const auto& a = r.goals;
    std::cout << "\n" << label << "\n"
        << "  Delivery: " << decimal(y.deliveryPct) << "%   OTIF: "
        << decimal(y.otifPct) << "%   Cost share: " << decimal(y.costPct) << "%\n"
        << "  Undelivered: " << y.pending
        << "   Delivered outside OTIF: " << y.missed << "\n"
        << "  Total cost (RUB): " << decimal(y.total)
        << "   Per delivery: " << (y.hasUnitCost ? decimal(y.unitCost) : "n/a") << "\n"
        << "  Additional OTIF orders needed: " << a.extraOrders
        << "   Over budget (RUB): " << decimal(a.costExcess) << "\n";
}

void printComparison(const Comparison& result) {
    for (std::size_t i = 0; i < result.reports.size(); ++i)
        printPeriod("Period " + std::to_string(i + 1), result.reports[i]);
    printPeriod("Combined", result.combined);
    const auto& delta = result.change;
    std::cout << "\nBest period: " << result.bestIndex + 1
              << "   Both targets met: " << result.compliant << "\n"
              << "First to last (percentage points)\n"
              << "  Delivery: " << decimal(delta.deliveryPoints)
              << "   OTIF: " << decimal(delta.otifPoints)
              << "   Cost share: " << decimal(delta.costPoints) << "\n"
              << "  Unit cost change (RUB): "
              << (delta.comparable ? decimal(delta.unitDifference) : "n/a") << "\n";
}

int run(int argc, char** argv) {
    if (argc > 3 || (argc == 3 && std::string(argv[2]) != "--json")) {
        std::cerr << "Usage: logistics [periods.json [--json]]\n";
        return 2;
    }
    const Series data = argc > 1 ? load(argv[1]) : interactive();
    if (data.periods.size() == 1) {
        printPeriod("Result", evaluatePeriod(data.periods.front(), data.targets));
        return 0;
    }
    const auto result = comparePeriods(data);
    if (argc == 3) std::cout << to_json(result) << '\n';
    else printComparison(result);
    return 0;
}
} // namespace cli

int main(int argc, char** argv) {
    try {
        return cli::run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
