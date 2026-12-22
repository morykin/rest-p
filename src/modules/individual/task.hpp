#pragma once
// ============================================================================
// МОДУЛЬ INDIVIDUAL: каркас роута.
// Не содержит математики — только вызовы функций варианта.
// ============================================================================

#include <string>
#include "../../lib/httplib.h"
#include "../../database.hpp"
#include "../../json.hpp"
#include "../../routes/auth.hpp"

// ────────────────────────────────────────────────────────────────────────────
// ПОДКЛЮЧИТЕ СВОЙ ВАРИАНТ ЗДЕСЬ (замените одну строку).
// ────────────────────────────────────────────────────────────────────────────
#include "variant_mine.hpp"

namespace Individual {
    using namespace std;
    using namespace httplib;

    template<class Parse, class Validate, class Compute>
    inline void process(const Request& req, Response& res,
                        Parse parse, Validate validate, Compute compute) {
            string role, name;
            int uid = Auth::auth(req, role, name);
            if (!uid) { res.status = 401; return; }

            const auto in = parse(req.body);
            const string err = validate(in);
            if (!err.empty()) {
                JObj o; o.str("error", err);
                res.status = 400;
                res.set_content(o.str(), "application/json");
                return;
            }

            const string result = TaskVariant::to_json(compute(in));
            if (!db_run("INSERT INTO works (user_id,datetime,input_json,result_json) "
                   "VALUES (?,?,?,?);",
                   {to_string(uid), now_iso(), req.body, result})) {
                res.status = 500;
                res.set_content(R"({"error":"Cannot save calculation"})", "application/json");
                return;
            }
            res.set_content(result, "application/json");
    }

    inline void init_routes(Server& svr) {
        using namespace TaskVariant;
        svr.Post("/api/v1.1/works/calc-individual", [](const Request& req, Response& res) {
            process(req, res, TaskVariant::parse, TaskVariant::validate, calculate);
        });
        svr.Post("/api/v1.1/works/compare-individual", [](const Request& req, Response& res) {
            process(req, res, parseSeries, validateSeries, comparePeriods);
        });

        // ─── GET /works/history-individual ──────────────────────────────────
        svr.Get("/api/v1.1/works/history-individual", [](const Request& req, Response& res) {
            string role, name;
            int uid = Auth::auth(req, role, name);
            if (!uid) { res.status = 401; return; }

            int limit = MAX_HISTORY_LIMIT;
            if (req.has_param("limit")) {
                try { limit = clamp(stoi(req.get_param_value("limit")), 0, MAX_HISTORY_LIMIT); }
                catch (...) {}
            }

            JArr arr;
            for (auto& r : db_all(
                "SELECT id,datetime,input_json,result_json FROM works "
                "WHERE user_id=" + to_string(uid) +
                " ORDER BY id DESC LIMIT " + to_string(limit) + ";")) {
                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("datetime", r[1]);
                o.raw("input", r[2]);
                o.raw("result", r[3]);
                arr.add(o.str());
            }
            res.set_content(arr.str(), "application/json");
        });
    }
}