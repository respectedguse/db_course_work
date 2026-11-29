#include "web_server.hpp"
#include "json.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::json;
using Rows = std::vector<std::vector<std::string>>;
namespace fs = std::filesystem;

namespace {
    void output(httplib::Response &res, const json &payload, int status = 200) {
        res.status = status;
        res.set_header("Cache-Control", "no-store");
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_content(payload.dump(), "application/json; charset=utf-8");
    }

    json objects(const Rows &rows, const std::vector<std::string> &keys) {
        json array = json::array();
        for (const auto &row : rows) {
            json item = json::object();
            for (size_t i = 0; i < keys.size() && i < row.size(); ++i) {
                item[keys[i]] = (row[i] == "NULL") ? json(nullptr) : json(row[i]);
            }
            array.push_back(std::move(item));
        }
        return array;
    }

    std::string trim(const std::string &value) {
        size_t first = 0;
        while (first < value.size() &&
               std::isspace(static_cast<unsigned char>(value[first]))) {
            ++first;
        }
        size_t last = value.size();
        while (last > first &&
               std::isspace(static_cast<unsigned char>(value[last - 1]))) {
            --last;
        }
        return value.substr(first, last - first);
    }

    const std::vector<std::string> transport_keys = {
        "id", "bus_name", "bus_type", "license_plate", "amount_places"
    };
    const std::vector<std::string> driver_keys = {"id", "surname", "name"};
    const std::vector<std::string> station_keys = {"id", "name", "address", "phone"};
    const std::vector<std::string> passenger_keys = {"id", "surname", "name", "phone"};
    const std::vector<std::string> route_keys = {"id", "number_route", "departure", "arrival"};
    const std::vector<std::string> route_stop_keys = {
        "station_order", "id_station", "name", "dist_prev_station"
    };
    const std::vector<std::string> trip_keys = {
        "id", "route_number", "license_plate", "driver",
        "date_dispatch", "time_dispatch", "date_arrive", "time_arrive"
    };
    const std::vector<std::string> ticket_keys = {
        "id", "code_ticket", "id_trip", "passenger", "place_number",
        "departure", "arrival", "ticket_price", "ticket_status", "sale_date"
    };

    int positive_int(const std::string &text) {
        if (text.empty()) {
            throw std::invalid_argument("Потрібно вказати числове значення.");
        }
        size_t used = 0;
        long long value = 0;
        try {
            value = std::stoll(text, &used, 10);
        } catch (const std::exception &) {
            throw std::invalid_argument("Некоректний цілий номер.");
        }
        if (used != text.size() || value <= 0 || value > std::numeric_limits<int>::max()) {
            throw std::invalid_argument("Номер має бути додатним цілим числом.");
        }
        return static_cast<int>(value);
    }

    int nonnegative_int(const std::string &text, int maximum) {
        if (text.empty()) {
            throw std::invalid_argument("Числовий параметр обов'язковий.");
        }
        size_t used = 0;
        long long value = 0;
        try {
            value = std::stoll(text, &used, 10);
        } catch (const std::exception &) {
            throw std::invalid_argument("Некоректне ціле число.");
        }
        if (used != text.size() || value < 0 || value > maximum) {
            throw std::invalid_argument("Неприпустиме числове значення.");
        }
        return static_cast<int>(value);
    }

    int query_int(const httplib::Request &req, const char *key) {
        if (!req.has_param(key)) {
            throw std::invalid_argument(std::string("Відсутній параметр: ") + key);
        }
        return positive_int(req.get_param_value(key));
    }

    std::string query_text(const httplib::Request &req, const char *key) {
        if (!req.has_param(key) || req.get_param_value(key).empty()) {
            throw std::invalid_argument(std::string("Відсутній параметр: ") + key);
        }
        return req.get_param_value(key);
    }

    json body_json(const httplib::Request &req) {
        if (req.body.size() > 1024 * 1024) {
            throw std::invalid_argument("Надто великий запит.");
        }
        if (req.get_header_value("Content-Type").find("application/json") == std::string::npos) {
            throw std::invalid_argument("Потрібен Content-Type: application/json.");
        }
        auto data = json::parse(req.body);
        if (!data.is_object()) {
            throw std::invalid_argument("Очікується JSON-об'єкт.");
        }
        return data;
    }

    std::string string_field(const json &body, const char *key) {
        if (!body.contains(key) || !body.at(key).is_string()) {
            throw std::invalid_argument(std::string("Обов'язкове текстове поле: ") + key);
        }
        return trim(body.at(key).get<std::string>());
    }

    std::string optional_string_field(const json &body, const char *key) {
        if (!body.contains(key) || body.at(key).is_null()) {
            return "";
        }
        if (!body.at(key).is_string()) {
            throw std::invalid_argument(std::string("Некоректне поле: ") + key);
        }
        return trim(body.at(key).get<std::string>());
    }

    int int_field(const json &body, const char *key) {
        if (!body.contains(key) || !body.at(key).is_number_integer()) {
            throw std::invalid_argument(std::string("Обов'язкове ціле число: ") + key);
        }
        const long long v = body.at(key).get<long long>();
        if (v <= 0 || v > std::numeric_limits<int>::max()) {
            throw std::invalid_argument(std::string("Некоректне значення: ") + key);
        }
        return static_cast<int>(v);
    }

    double real_field(const json &body, const char *key) {
        if (!body.contains(key) || !body.at(key).is_number()) {
            throw std::invalid_argument(std::string("Обов'язкове число: ") + key);
        }
        return body.at(key).get<double>();
    }

    std::string normalized_bus_type(const json &body) {
        auto type = string_field(body, "bus_type");
        std::transform(type.begin(), type.end(), type.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        return type;
    }

    std::vector<RouteStop> read_stops(const json &body) {
        if (!body.contains("stops") || !body.at("stops").is_array()) {
            throw std::invalid_argument("Надішли список зупинок маршруту.");
        }
        const auto &arr = body.at("stops");
        if (arr.size() < 2 || arr.size() > 100) {
            throw std::invalid_argument("Маршрут має містити від 2 до 100 станцій.");
        }
        std::vector<RouteStop> result;
        result.reserve(arr.size());
        for (const auto &s : arr) {
            if (!s.is_object()) {
                throw std::invalid_argument("Некоректна зупинка маршруту.");
            }
            result.push_back({int_field(s, "id_station"), real_field(s, "dist_prev_station")});
        }
        return result;
    }

    json message_ok() {
        return json{{"ok", true}};
    }

    void require_local_origin(const httplib::Request &req) {
        const std::string origin = req.get_header_value("Origin");
        if (!origin.empty()) {
            const std::string host = req.get_header_value("Host");
            if (origin != "http://" + host) {
                throw std::invalid_argument("Запити з іншого сайту заборонені.");
            }
        }
    }
}

WebServer::WebServer(Database &database)
    : transport(database),
      driver(database),
      station(database),
      passenger(database),
      route(database),
      trip(database),
      ticket(database),
      route_search(database),
      reports(database) {
    register_routes();
}

bool WebServer::run(const std::string &host, int port) {
    fs::path root;
    for (const auto &candidate : {fs::path("web"), fs::path("../web")}) {
        if (fs::exists(candidate / "index.html") && fs::exists(candidate / "app.js")) {
            root = fs::absolute(candidate);
            break;
        }
    }
    if (root.empty()) {
        throw std::runtime_error("Cannot find web/ directory with index.html, style.css, and app.js.");
    }
    if (!http.set_mount_point("/", root.string())) {
        throw std::runtime_error("Failed to mount static web directory.");
    }
    std::cout << "BusStation web: http://" << host << ':' << port << "\n";
    return http.listen(host, port);
}

void WebServer::stop() {
    http.stop();
}

void WebServer::register_routes() {
    http.set_payload_max_length(1024 * 1024);

    auto safe = [this](const httplib::Request &req,
                       httplib::Response &res,
                       const std::function<json()> &work,
                       int success = 200) {
        try {
            if (req.method == "POST" || req.method == "PUT" || req.method == "DELETE") {
                require_local_origin(req);
            }
            std::lock_guard<std::mutex> guard(db_mutex);
            output(res, work(), success);
        } catch (const json::exception &e) {
            output(res, {{"error", std::string("Некоректний JSON: ") + e.what()}}, 400);
        } catch (const std::invalid_argument &e) {
            output(res, {{"error", e.what()}}, 400);
        } catch (const std::out_of_range &e) {
            output(res, {{"error", std::string("Значення поза допустимими межами: ") + e.what()}}, 400);
        } catch (const std::runtime_error &e) {
            output(res, {{"error", e.what()}}, 409);
        } catch (const std::exception &e) {
            std::cerr << "Web internal error: " << e.what() << '\n';
            output(res, {{"error", "Внутрішня помилка сервера."}}, 500);
        }
    };

    auto get = [this, safe](const std::string &path,
                            const std::function<json(const httplib::Request &)> &work) {
        http.Get(path, [safe, work](const httplib::Request &req, httplib::Response &res) {
            safe(req, res, [&]() { return json{{"data", work(req)}}; });
        });
    };

    auto edit = [this, safe](const std::string &path,
                             const char *method,
                             const std::function<json(const httplib::Request &, const json &)> &work,
                             int status = 200) {
        auto handler = [safe, work, status](const httplib::Request &req, httplib::Response &res) {
            safe(req, res, [&]() { return work(req, body_json(req)); }, status);
        };
        if (std::string(method) == "POST") {
            http.Post(path, handler);
        } else if (std::string(method) == "PUT") {
            http.Put(path, handler);
        }
    };

    auto del = [this, safe](const std::string &path, const std::function<void(int)> &work) {
        http.Delete(path, [safe, work](const httplib::Request &req, httplib::Response &res) {
            safe(req, res, [&]() {
                work(positive_int(req.matches[1].str()));
                return message_ok();
            });
        });
    };

    // HEALTH
    get("/api/health", [this](const httplib::Request &) -> json {
        return {
            {"status", "ok"},
            {"counts", {
                {"transport", transport.get_all_transport().size()},
                {"drivers", driver.get_all_drivers().size()},
                {"stations", station.get_all_stations().size()},
                {"passengers", passenger.get_all_passengers().size()},
                {"routes", route.get_all_routes().size()},
                {"trips", trip.get_all_trips().size()},
                {"tickets", ticket.get_all_tickets().size()}
            }}
        };
    });

    // TRANSPORT
    get("/api/transport", [this](const httplib::Request &) {
        return objects(transport.get_all_transport(), transport_keys);
    });
    edit("/api/transport", "POST", [this](const httplib::Request &, const json &b) {
        transport.add_transport(string_field(b, "bus_name"),
                                normalized_bus_type(b),
                                string_field(b, "license_plate"),
                                int_field(b, "amount_places"));
        return message_ok();
    }, 201);
    edit(R"(/api/transport/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        const int id = positive_int(r.matches[1].str());
        if (transport.get_transport_by_id(id).empty()) {
            throw std::runtime_error("Транспорт не знайдено.");
        }
        const std::string name = string_field(b, "bus_name");
        const std::string type = normalized_bus_type(b);
        const std::string plate = string_field(b, "license_plate");
        const int places = int_field(b, "amount_places");
        transport.update_transport(id, name, type, plate, places);
        return message_ok();
    });
    del(R"(/api/transport/(\d+))", [this](int id) {
        if (transport.get_transport_by_id(id).empty()) {
            throw std::runtime_error("Транспорт не знайдено.");
        }
        transport.delete_transport(id);
        if (!transport.get_transport_by_id(id).empty()) {
            throw std::runtime_error("Автобус має пов'язані рейси, видалення неможливе.");
        }
    });

    // DRIVERS
    get("/api/drivers", [this](const httplib::Request &) {
        return objects(driver.get_all_drivers(), driver_keys);
    });
    edit("/api/drivers", "POST", [this](const httplib::Request &, const json &b) {
        driver.add_driver(string_field(b, "surname"), string_field(b, "name"));
        return message_ok();
    }, 201);
    edit(R"(/api/drivers/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        const int id = positive_int(r.matches[1].str());
        if (driver.get_driver_by_id(id).empty()) {
            throw std::runtime_error("Водія не знайдено.");
        }
        driver.update_driver(id, string_field(b, "surname"), string_field(b, "name"));
        return message_ok();
    });
    del(R"(/api/drivers/(\d+))", [this](int id) {
        if (driver.get_driver_by_id(id).empty()) {
            throw std::runtime_error("Водія не знайдено.");
        }
        driver.delete_driver(id);
        if (!driver.get_driver_by_id(id).empty()) {
            throw std::runtime_error("Водій закріплений за рейсами.");
        }
    });

    // STATIONS
    get("/api/stations", [this](const httplib::Request &) {
        return objects(station.get_all_stations(), station_keys);
    });
    edit("/api/stations", "POST", [this](const httplib::Request &, const json &b) {
        station.add_station(string_field(b, "name"),
                            string_field(b, "address"),
                            optional_string_field(b, "phone"));
        return message_ok();
    }, 201);
    edit(R"(/api/stations/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        const int id = positive_int(r.matches[1].str());
        if (station.get_station_by_id(id).empty()) {
            throw std::runtime_error("Станцію не знайдено.");
        }
        station.update_station(id,
                               string_field(b, "name"),
                               string_field(b, "address"),
                               optional_string_field(b, "phone"));
        return message_ok();
    });
    del(R"(/api/stations/(\d+))", [this](int id) {
        if (station.get_station_by_id(id).empty()) {
            throw std::runtime_error("Станцію не знайдено.");
        }
        station.delete_station(id);
        if (!station.get_station_by_id(id).empty()) {
            throw std::runtime_error("Станція використовується маршрутом або квитком.");
        }
    });

    // PASSENGERS
    get("/api/passengers", [this](const httplib::Request &r) {
        const bool by_phone = r.has_param("phone") && !r.get_param_value("phone").empty();
        return objects(by_phone ? passenger.get_passenger_by_phone(r.get_param_value("phone"))
                                : passenger.get_all_passengers(),
                       passenger_keys);
    });
    edit("/api/passengers", "POST", [this](const httplib::Request &, const json &b) {
        passenger.add_passenger(string_field(b, "surname"),
                                string_field(b, "name"),
                                string_field(b, "phone"));
        return message_ok();
    }, 201);
    edit(R"(/api/passengers/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        const int id = positive_int(r.matches[1].str());
        if (passenger.get_passenger_by_id(id).empty()) {
            throw std::runtime_error("Пасажира не знайдено.");
        }
        passenger.update_passenger(id,
                                   string_field(b, "surname"),
                                   string_field(b, "name"),
                                   string_field(b, "phone"));
        return message_ok();
    });
    del(R"(/api/passengers/(\d+))", [this](int id) {
        if (passenger.get_passenger_by_id(id).empty()) {
            throw std::runtime_error("Пасажира не знайдено.");
        }
        passenger.delete_passenger(id);
        if (!passenger.get_passenger_by_id(id).empty()) {
            throw std::runtime_error("Пасажир має квитки і не може бути видалений.");
        }
    });

    // ROUTES
    get("/api/routes", [this](const httplib::Request &) {
        return objects(route.get_all_routes(), route_keys);
    });
    get(R"(/api/routes/(\d+)/stops)", [this](const httplib::Request &r) {
        return objects(route.get_route_stops_table(positive_int(r.matches[1].str())), route_stop_keys);
    });
    edit("/api/routes", "POST", [this](const httplib::Request &, const json &b) {
        route.add_route(string_field(b, "number_route"), read_stops(b));
        return message_ok();
    }, 201);
    edit(R"(/api/routes/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        const int id = positive_int(r.matches[1].str());
        if (route.get_route_by_id(id).empty()) {
            throw std::runtime_error("Маршрут не знайдено.");
        }
        route.update_route(id, string_field(b, "number_route"), read_stops(b));
        return message_ok();
    });
    del(R"(/api/routes/(\d+))", [this](int id) {
        route.delete_route(id);
    });

    // TRIPS
    get("/api/trips", [this](const httplib::Request &r) {
        Rows rows;
        if (r.has_param("route_id") && !r.get_param_value("route_id").empty()) {
            rows = trip.get_trips_by_route(positive_int(r.get_param_value("route_id")));
        } else if (r.has_param("date") && !r.get_param_value("date").empty()) {
            rows = trip.get_trips_by_date(r.get_param_value("date"));
        } else {
            rows = trip.get_all_trips();
        }
        return objects(rows, trip_keys);
    });
    get(R"(/api/trips/(\d+)/details)", [this](const httplib::Request &r) {
        return objects(trip.get_trip_form_data(positive_int(r.matches[1].str())),
                       {"id", "id_route", "id_transport", "id_driver",
                        "date_dispatch", "time_dispatch", "date_arrive", "time_arrive"});
    });
    edit("/api/trips", "POST", [this](const httplib::Request &, const json &b) {
        trip.add_trip(int_field(b, "id_route"),
                      int_field(b, "id_transport"),
                      int_field(b, "id_driver"),
                      string_field(b, "date_dispatch"),
                      string_field(b, "time_dispatch"),
                      string_field(b, "date_arrive"),
                      string_field(b, "time_arrive"));
        return message_ok();
    }, 201);
    edit(R"(/api/trips/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        trip.update_trip(positive_int(r.matches[1].str()),
                         int_field(b, "id_route"),
                         int_field(b, "id_transport"),
                         int_field(b, "id_driver"),
                         string_field(b, "date_dispatch"),
                         string_field(b, "time_dispatch"),
                         string_field(b, "date_arrive"),
                         string_field(b, "time_arrive"));
        return message_ok();
    });
    del(R"(/api/trips/(\d+))", [this](int id) {
        trip.delete_trip(id);
    });

    // TICKETS
    get("/api/tickets", [this](const httplib::Request &r) {
        Rows rows;
        if (r.has_param("trip_id") && !r.get_param_value("trip_id").empty()) {
            rows = ticket.get_tickets_by_trip(positive_int(r.get_param_value("trip_id")));
        } else if (r.has_param("code") && !r.get_param_value("code").empty()) {
            rows = ticket.get_ticket_by_code(r.get_param_value("code"));
        } else {
            rows = ticket.get_all_tickets();
        }
        return objects(rows, ticket_keys);
    });
    get(R"(/api/tickets/(\d+)/details)", [this](const httplib::Request &r) {
        return objects(ticket.get_ticket_form_data(positive_int(r.matches[1].str())),
                       {"id", "id_trip", "id_passenger", "place_number",
                        "id_station_dispatch", "id_station_arrive",
                        "ticket_price", "ticket_status", "code_ticket"});
    });
    get("/api/tickets/available-seats", [this](const httplib::Request &r) {
        return ticket.get_available_places(query_int(r, "trip_id"),
                                           query_int(r, "from"),
                                           query_int(r, "to"));
    });

    auto read_ticket_ids = [](const json &b) {
        return std::vector<int>{
            int_field(b, "id_trip"),
            int_field(b, "id_passenger"),
            int_field(b, "place_number"),
            int_field(b, "id_station_dispatch"),
            int_field(b, "id_station_arrive")
        };
    };

    edit("/api/tickets/book", "POST", [this, read_ticket_ids](const httplib::Request &, const json &b) {
        const auto ids = read_ticket_ids(b);
        const std::string code = ticket.book_ticket(ids[0], ids[1], ids[2], ids[3], ids[4],
                                                    real_field(b, "ticket_price"));
        return json{{"ok", true}, {"code", code}};
    }, 201);
    edit("/api/tickets/buy", "POST", [this, read_ticket_ids](const httplib::Request &, const json &b) {
        const auto ids = read_ticket_ids(b);
        const std::string code = ticket.buy_ticket(ids[0], ids[1], ids[2], ids[3], ids[4],
                                                   real_field(b, "ticket_price"));
        return json{{"ok", true}, {"code", code}};
    }, 201);
    http.Post(R"(/api/tickets/([^/]+)/sell)", [safe, this](const httplib::Request &r, httplib::Response &res) {
        safe(r, res, [&]() {
            ticket.sell_booked_ticket(r.matches[1].str());
            return message_ok();
        });
    });
    http.Post(R"(/api/tickets/([^/]+)/cancel)", [safe, this](const httplib::Request &r, httplib::Response &res) {
        safe(r, res, [&]() {
            ticket.cancel_booking(r.matches[1].str());
            return message_ok();
        });
    });
    edit(R"(/api/tickets/(\d+))", "PUT", [this](const httplib::Request &r, const json &b) {
        ticket.update_ticket(positive_int(r.matches[1].str()),
                             int_field(b, "id_passenger"),
                             int_field(b, "place_number"),
                             int_field(b, "id_station_dispatch"),
                             int_field(b, "id_station_arrive"),
                             real_field(b, "ticket_price"));
        return message_ok();
    });
    del(R"(/api/tickets/(\d+))", [this](int id) {
        ticket.delete_ticket(id);
    });

    // ROUTE SEARCH
    get("/api/search/direct", [this](const httplib::Request &r) {
        return objects(route_search.get_direct_routes(query_int(r, "from"), query_int(r, "to")),
                       {"id", "number_route", "from_order", "to_order"});
    });
    get("/api/search/connections", [this](const httplib::Request &r) -> json {
        const int transfers = r.has_param("max_transfers")
            ? nonnegative_int(r.get_param_value("max_transfers"), 2)
            : 2;
        const auto options = route_search.find_routes(query_int(r, "from"),
                                                      query_int(r, "to"),
                                                      query_text(r, "date"),
                                                      query_text(r, "time"),
                                                      transfers);
        json data = json::array();
        for (const auto &o : options) {
            json legs = json::array();
            for (const auto &l : o.legs) {
                legs.push_back({
                    {"trip_id", l.trip_id},
                    {"route_number", l.route_number},
                    {"from_station", l.from_station},
                    {"to_station", l.to_station},
                    {"from_name", l.from_name},
                    {"to_name", l.to_name},
                    {"departure", l.departure},
                    {"arrival", l.arrival}
                });
            }
            data.push_back({
                {"transfers", o.transfers},
                {"duration_minutes", o.duration_minutes},
                {"legs", legs}
            });
        }
        return data;
    });

    // REPORTS
    get("/api/reports/cash", [this](const httplib::Request &r) {
        const auto report = reports.get_cash_report(query_int(r, "year"), query_int(r, "month"));
        return json{
            {"rows", objects(report.rows, {"sale_date", "number_route", "tickets_sold", "total_uah"})},
            {"tickets", report.tickets},
            {"total_uah", report.total_uah}
        };
    });
    get("/api/reports/route-load", [this](const httplib::Request &r) {
        const auto report = reports.get_route_load(query_text(r, "from"), query_text(r, "to"));
        return objects(report.rows, {"id", "number_route", "trips", "tickets", "passenger_km", "seat_km", "load"});
    });
    get("/api/reports/bus-driver-load", [this](const httplib::Request &r) {
        const auto report = reports.get_bus_driver_load(query_text(r, "from"), query_text(r, "to"));
        return json{
            {"buses", objects(report.buses, {"id", "transport", "trips", "distance_km", "tickets", "load"})},
            {"drivers", objects(report.drivers, {"id", "driver", "trips", "hours", "distance_km", "tickets", "load"})}
        };
    });

    http.set_error_handler([](const httplib::Request &req, httplib::Response &res) {
        if (req.path.rfind("/api/", 0) == 0 && res.status == 404) {
            output(res, {{"error", "Такого API-ендпоінту немає."}}, 404);
        }
    });
}