// routes_search.cpp
// Trie-based autocomplete for the Explore search box.
//
//   GET /api/search/autocomplete?q=tech%20mun&limit=8
//
// Response:
//   { "query": "tech mun", "algorithm": "cpp-trie",
//     "suggestions": [ { "slug", "name", "city", "country", "matchedOn", "corrected" }, ... ],
//     "corrections": [ "bocconni -> bocconi" ],
//     "completions": [ "munich", ... ] }
//
// The SearchService is built once at start-up and only read afterwards, so many
// requests can read it at the same time; this route doesn't need ctx.lock.

#include "app_context.hpp"

#include <cstdlib>
#include "services/search_service.hpp"

using namespace std;

void registerSearchRoutes(App& app, const SearchService& search) {

    CROW_ROUTE(app, "/api/search/autocomplete").methods("GET"_method)
    ([&search](const crow::request& req) {
        const char* qParam = req.url_params.get("q");
        string q = qParam ? qParam : "";
        if (q.size() > 100) q = q.substr(0, 100);     // nobody types 100 letters into a search box

        int limit = 8;
        const char* limitParam = req.url_params.get("limit");
        if (limitParam != nullptr && *limitParam != '\0') {
            int parsed = atoi(limitParam);
            if (parsed >= 1 && parsed <= 20) limit = parsed;
        }

        SearchResult result = search.autocomplete(q, limit);

        crow::json::wvalue body;
        body["query"] = result.query;
        body["algorithm"] = "cpp-trie";
        body["suggestions"] = crow::json::wvalue::list();
        for (int i = 0; i < result.suggestions.size(); i++) {
            const SearchSuggestion& s = result.suggestions[i];
            body["suggestions"][i]["slug"] = s.slug;
            body["suggestions"][i]["name"] = s.name;
            body["suggestions"][i]["city"] = s.city;
            body["suggestions"][i]["country"] = s.country;
            body["suggestions"][i]["matchedOn"] = s.matchedOn;
            body["suggestions"][i]["corrected"] = s.corrected;
        }
        body["corrections"] = crow::json::wvalue::list();
        for (int i = 0; i < result.corrections.size(); i++) body["corrections"][i] = result.corrections[i];
        body["completions"] = crow::json::wvalue::list();
        for (int i = 0; i < result.completions.size(); i++) body["completions"][i] = result.completions[i];
        return crow::response(200, body);
    });
}
