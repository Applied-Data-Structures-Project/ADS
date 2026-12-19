// routes_discovery.cpp
// Saved universities and FIFO notification queue routes.
//
//   GET    /api/saved                      my saved university slugs (in save order)
//   POST   /api/saved/<slug>               save one university slug
//   DELETE /api/saved/<slug>               remove one university slug
//   GET    /api/notifications              my notifications oldest-first + unreadCount
//   POST   /api/notifications              push one notification to the queue
//   POST   /api/notifications/read-oldest  mark the front (oldest unread) notification read
//   POST   /api/notifications/read-all     mark all unread notifications read
//   GET    /api/demand                     aggregate partner demand & seat competitiveness (no PII)

#include "app_context.hpp"
#include "services/recommender_service.hpp"

using namespace std;

static crow::json::wvalue recommendationItemJson(const UniversityRecommendation& r) {
    crow::json::wvalue item;
    item["slug"] = r.slug;
    item["name"] = r.name;
    item["country"] = r.country;
    item["city"] = r.city;
    item["region"] = r.region;
    item["fitScore"] = r.fitScore;
    item["eligible"] = r.eligible;
    item["provisional"] = r.provisional;
    item["eligibilityReason"] = r.eligibilityReason;
    if (r.minGpaHost > 0.0) item["minGpaHost"] = r.minGpaHost;
    else item["minGpaHost"] = nullptr;
    item["estimatedSemesterCostUsd"] = r.estimatedSemesterCostUsd;
    item["withinBudget"] = r.withinBudget;
    item["deadline"] = r.deadline;
    item["matchSummary"] = r.matchSummary;
    return item;
}

static crow::json::wvalue savedResponse(const DiscoveryService& discovery, const string& email) {
    Vector<string> slugs = discovery.savedOf(email);
    crow::json::wvalue body;
    body["saved"] = crow::json::wvalue::list();
    for (int i = 0; i < slugs.size(); i++) {
        body["saved"][i] = slugs[i];
    }
    return body;
}

static crow::json::wvalue sortedSavedResponse(AppContext& ctx, const string& email, const string& sortBy) {
    Vector<string> slugs = ctx.discovery.savedOf(email);
    Vector<University> savedUnis;
    savedUnis.reserve(slugs.size());
    for (int i = 0; i < slugs.size(); i++) {
        const University* u = ctx.universities.find(slugs[i]);
        if (u != nullptr) savedUnis.push_back(*u);
    }

    StudentRecord student;
    if (const StudentRecord* found = ctx.students.find(email)) {
        student = *found;
    } else {
        student.email = email;
    }

    Vector<UniversityRecommendation> ordered =
        RecommenderService::sortSaved(student, savedUnis, sortBy);

    crow::json::wvalue body;
    body["sort"] = sortBy;
    body["algorithm"] = (sortBy == "deadline") ? "cpp-min-heap"
                        : (sortBy == "fit" || sortBy == "cost") ? "cpp-merge-sort"
                                                                : "save-order";
    body["saved"] = crow::json::wvalue::list();
    body["items"] = crow::json::wvalue::list();
    for (int i = 0; i < slugs.size(); i++) body["saved"][i] = slugs[i];
    for (int i = 0; i < ordered.size(); i++) body["items"][i] = recommendationItemJson(ordered[i]);
    return body;
}

static crow::json::wvalue notificationsResponse(const DiscoveryService& discovery, const string& email) {
    Vector<Notification> list = discovery.notificationsOf(email);
    crow::json::wvalue body;
    body["notifications"] = crow::json::wvalue::list();
    for (int i = 0; i < list.size(); i++) {
        crow::json::wvalue item;
        item["id"] = list[i].id;
        item["message"] = list[i].message;
        item["createdAt"] = list[i].createdAt;
        item["read"] = list[i].read;
        body["notifications"][i] = std::move(item);
    }
    body["unreadCount"] = discovery.unreadCount(email);
    return body;
}

void registerDiscoveryRoutes(App& app, AppContext& ctx) {

    // GET /api/saved   (optional ?sort=deadline|fit|cost uses C++ Min-Heap / mergeSort)
    CROW_ROUTE(app, "/api/saved").methods("GET"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        const char* sortParam = req.url_params.get("sort");
        string sortBy = sortParam ? string(sortParam) : "";

        lock_guard<mutex> guard(ctx.lock);
        if (!sortBy.empty()) {
            return crow::response(200, sortedSavedResponse(ctx, email, sortBy));
        }
        return crow::response(200, savedResponse(ctx.discovery, email));
    });

    // POST /api/saved/<slug>
    CROW_ROUTE(app, "/api/saved/<string>").methods("POST"_method)
    ([&ctx](const crow::request& req, const string& slug) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        string error;
        if (!ctx.discovery.saveUniversity(email, slug, nowText(), error)) {
            return jsonError(400, error);
        }
        return crow::response(200, savedResponse(ctx.discovery, email));
    });

    // DELETE /api/saved/<slug>
    CROW_ROUTE(app, "/api/saved/<string>").methods("DELETE"_method)
    ([&ctx](const crow::request& req, const string& slug) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        string error;
        if (!ctx.discovery.removeUniversity(email, slug, error)) {
            return jsonError(400, error);
        }
        return crow::response(200, savedResponse(ctx.discovery, email));
    });

    // GET /api/notifications
    CROW_ROUTE(app, "/api/notifications").methods("GET"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        ctx.discovery.ensureWelcomeNotification(email, nowText());
        return crow::response(200, notificationsResponse(ctx.discovery, email));
    });

    // POST /api/notifications   (body: { "message": "..." })
    CROW_ROUTE(app, "/api/notifications").methods("POST"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");
        auto body = crow::json::load(req.body);
        if (!body) return jsonError(400, "The request is not valid JSON.");

        lock_guard<mutex> guard(ctx.lock);
        string error;
        int id = ctx.discovery.notify(email, jsonText(body, "message"), nowText(), error);
        if (id < 0) return jsonError(400, error);

        crow::json::wvalue res = notificationsResponse(ctx.discovery, email);
        res["id"] = id;
        return crow::response(201, res);
    });

    // POST /api/notifications/read-oldest
    CROW_ROUTE(app, "/api/notifications/read-oldest").methods("POST"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        string error;
        int readId = ctx.discovery.markOldestRead(email, error);
        if (readId < 0) return jsonError(500, error);

        crow::json::wvalue res = notificationsResponse(ctx.discovery, email);
        res["readId"] = readId;
        return crow::response(200, res);
    });

    // POST /api/notifications/read-all
    CROW_ROUTE(app, "/api/notifications/read-all").methods("POST"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        string error;
        if (!ctx.discovery.markAllRead(email, error)) {
            return jsonError(500, error);
        }
        return crow::response(200, notificationsResponse(ctx.discovery, email));
    });

    // GET /api/demand  (aggregate partner demand & seat competitiveness; zero student PII)
    CROW_ROUTE(app, "/api/demand").methods("GET"_method)
    ([&ctx](const crow::request& req) {
        string email = currentUser(req);
        if (email.empty()) return jsonError(401, "Sign in with your AUC account.");

        lock_guard<mutex> guard(ctx.lock);
        Vector<AdminPartnerDemand> demand = ctx.admin.listPartnerDemand();

        crow::json::wvalue body;
        body["count"] = demand.size();
        body["items"] = crow::json::wvalue::list();
        for (int i = 0; i < demand.size(); i++) {
            crow::json::wvalue item;
            item["slug"] = demand[i].slug;
            item["seats"] = demand[i].seats;
            item["seatsAssumed"] = demand[i].seatsAssumed;
            item["firstChoiceDemand"] = demand[i].firstChoiceDemand;
            item["totalDemand"] = demand[i].totalDemand;
            item["competition"] = demand[i].competition;
            body["items"][i] = std::move(item);
        }
        return crow::response(200, body);
    });
}
