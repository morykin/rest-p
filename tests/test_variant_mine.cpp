#include "../src/modules/individual/variant_mine.hpp"
#include <iostream>
#include <vector>

using namespace TaskVariant;
using namespace std;

int main(int argc, char** argv) {
    const string base = R"({"orders":200,"delivered":190,"otif":180,"transport":30000,"warehouse":12000,"other":3000,"revenue":500000})";
    auto change = [&](string key, string value) {
        auto i = base.find("\"" + key + "\":") + key.size() + 3;
        return string(base).replace(i, base.find_first_of(",}", i) - i, value);
    };
    int index = 0, failures = 0;
    int selected = argc > 1 ? stoi(argv[1]) : 0;
    auto check = [&](string title, bool ok) {
        ++index;
        if (selected && selected != index) return;
        cout << 'T' << setw(2) << setfill('0') << index
             << (ok ? " PASS " : " FAIL ") << title << '\n';
        if (!ok) ++failures;
    };
    auto valid = [](const string& body) { return validate(parse(body)).empty(); };
    auto in = parse(base);
    auto y = calculate(in);
    check("valid request", valid(base));
    check("total", y.total == 4500000);
    check("undelivered", y.pending == 10);
    check("delivered outside OTIF", y.missed == 10);
    check("delivery rate", y.deliveryPct == 9500);
    check("OTIF rate", y.otifPct == 9000);
    check("share of revenue", y.costPct == 900);
    check("unit cost", y.hasUnitCost && y.unitCost == 23684);
    check("JSON", to_json(y) == R"({"total_cost":45000.00,"undelivered":10,"delivered_not_otif":10,"delivery_pct":95.00,"otif_pct":90.00,"cost_pct":9.00,"cost_per_delivery":236.84})");
    Input zero{1,0,0,0,0,0,1,{}};
    check("no deliveries", validate(zero).empty() && !calculate(zero).hasUnitCost);
    check("null", to_json(calculate(zero)).find(":null}") != string::npos);
    Input full{1,1,1,0,0,0,1,{}};
    check("perfect service", calculate(full).otifPct == 10000);
    check("zero cost", calculate(full).unitCost == 0);
    Input high{maxOrders,maxOrders,0,maxMoney,maxMoney,maxMoney,1,{}};
    check("upper limit", validate(high).empty());
    check("maximum ratio", calculate(high).costPct == 30000000000000000LL);
    check("round half up", calculate({3,2,1,1,0,0,1,{}}).unitCost == 1);
    check("one third", calculate({3,2,1,1,0,0,1,{}}).otifPct == 3333);
    check("kopecks", parse(change("other","0.01")).other == 1);
    check("tenths", parse(change("other","0.1")).other == 10);
    check("whitespace", valid(" \n" + base + "\t"));
    check("field order", valid(R"({"revenue":1,"otif":0,"other":0,"warehouse":0,"transport":0,"delivered":0,"orders":1})"));
    check("revenue max", valid(change("revenue","10000000000.00")));
    for (auto& [key, value] : vector<pair<string,string>>{
        {"orders","0"},{"orders","1000001"},{"orders","-1"},{"orders","1.5"},
        {"delivered","201"},{"delivered","-1"},{"otif","191"},{"otif","-1"},
        {"transport","-1"},{"warehouse","-1"},{"other","-1"},{"revenue","0"},
        {"revenue","10000000000.01"},{"transport","10000000001"},
        {"other","0.001"},{"other","1."},{"other","01"},{"other","1e2"},
        {"other","null"},{"other","\"1\""},{"other","9999999999999999999999"}
    }) check("reject " + key + "=" + value, !valid(change(key,value)));
    check("missing key", !valid(base.substr(0,base.find(",\"revenue")) + "}"));
    check("duplicate", !valid("{\"orders\":1," + base.substr(1)));
    check("unknown", !valid("{\"extra\":1," + base.substr(1)));
    check("array", !valid("[]"));
    check("trailing data", !valid(base + "x"));
    return failures || index != 48 || selected > index || selected < 0;
}
