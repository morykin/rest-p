#include "../src/modules/individual/variant_mine.hpp"
#include <iostream>
using namespace TaskVariant;

int main(int argc, char** argv) {
    int selected = argc > 1 ? std::stoi(argv[1]) : 0;
    int count = 0;
    int failed = 0;
    auto check = [&](const char* title, bool ok) {
        ++count;
        if (selected && count != selected) return;
        std::cout << "T" << count + 48 << (ok ? " PASS " : " FAIL ") << title << '\n';
        if (!ok) ++failed;
    };
    const std::string p = R"({"orders":3,"delivered":2,"otif":1,"transport":1,"warehouse":0,"other":0,"revenue":10})";
    auto body = "{\"periods\":[" + p + "," + p + "]}";
    auto valid = [](const std::string& text) {
        return validateSeries(parseSeries(text)).empty();
    };
    auto data = parseSeries(body);
    check("two periods", validateSeries(data).empty());
    check("defaults", data.targets.minOtif == 9500 && data.targets.maxCost == 1000);
    check("missing periods", !valid("{}"));
    check("empty", !valid(R"({"periods":[]})"));
    check("one period", !valid("{\"periods\":[" + p + "]}"));
    check("duplicate", !valid("{\"periods\":[]," + body.substr(1)));
    check("unknown", !valid("{\"a\":2," + body.substr(1)));
    check("bad suffix", !valid(body + "x"));
    check("bad array", !valid(R"({"periods":{}})"));
    check("negative target", !valid("{\"target_otif\":-1," + body.substr(1)));
    check("high target", !valid("{\"target_otif\":100.01," + body.substr(1)));
    check("high cost", !valid("{\"max_cost_pct\":101," + body.substr(1)));
    check("custom", valid("{\"max_cost_pct\":0,\"target_otif\":100," + body.substr(1)));
    check("missing data", !valid("{\"periods\":[" + p + ",{}]}"));
    check("trailing comma", !valid("{\"periods\":[" + p + "," + p + ",]}"));
    auto same = comparePeriods(data);
    check("stable tie", same.bestIndex == 0);
    check("order ceiling", same.reports[0].goals.requiredOrders == 3);
    check("exact budget", same.reports[0].goals.budgetMet);
    check("service below target", !same.reports[0].goals.serviceMet);
    check("zero delta", same.change.unitDifference == 0 && same.change.comparable);
    data.periods = {{200,190,180,3000000,1200000,300000,50000000,{}},
                    {100,100,96,1400000,600000,200000,20000000,{}},
                    {300,294,288,3900000,1800000,300000,75000000,{}}};
    const auto r = comparePeriods(data);
    check("best cost tie-break", r.bestIndex == 2);
    check("targets", r.compliant == 1);
    check("weighted service", r.combined.metrics.otifPct == 9400);
    check("weighted delivery", r.combined.metrics.deliveryPct == 9733);
    check("weighted unit cost", r.combined.metrics.unitCost == 21747);
    check("weighted cost share", r.combined.metrics.costPct == 876);
    check("over budget", r.reports[1].goals.costExcess == 200000);
    check("combined shortfall", r.combined.goals.extraOrders == 6);
    check("change OTIF", r.change.otifPoints == 600);
    check("change cost", r.change.costPoints == -100);
    check("change price", r.change.unitDifference == -3276);
    check("negative JSON", to_json(r).find("-32.76") != std::string::npos);
    data.periods[0].delivered = data.periods[0].otif = 0;
    check("null change", !comparePeriods(data).change.comparable);
    data.periods[1].otif = 101;
    check("indexed error", validateSeries(data).find("Period 2:") == 0);
    data.periods.assign(12, Input{maxOrders,maxOrders,maxOrders,maxMoney,
                                  maxMoney,maxMoney,1,{}});
    check("largest series", validateSeries(data).empty()
          && comparePeriods(data).combined.metrics.costPct == 30000000000000000LL);
    data.periods.push_back(Input{});
    check("13 periods", !validateSeries(data).empty());
    return failed || count != 36 || selected < 0 || selected > count;
}
