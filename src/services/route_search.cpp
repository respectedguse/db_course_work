#include "route_search.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace std;

namespace {
    class StopInfo {
    public:
        int id;
        string name;
        double distance;
    };

    bool is_leap(int year) {
        return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    }

    long long days_since_1970(int year, int month, int day) {
        static const int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        long long days = 0;

        for (int y = 1970; y < year; ++y) {
            days += is_leap(y) ? 366 : 365;
        }

        for (int m = 1; m < month; ++m) {
            days += month_days[m - 1];
            if (m == 2 && is_leap(year)) {
                ++days;
            }
        }

        return days + (day - 1);
    }

    bool is_digit_string(const string &s) {
        return all_of(s.begin(), s.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
    }

    long long parse_departure(const string &date, const string &time) {
        if (date.size() != 10 || date[4] != '-' || date[7] != '-' || !is_digit_string(date.substr(0, 4) + date.substr(5, 2) + date.substr(8, 2))) {
            throw invalid_argument("Date must have format YYYY-MM-DD.");
        }
        if (time.size() != 5 || time[2] != ':' || !is_digit_string(time.substr(0, 2) + time.substr(3, 2))) {
            throw invalid_argument("Time must have format HH:MM.");
        }

        int year = stoi(date.substr(0, 4));
        int month = stoi(date.substr(5, 2));
        int day = stoi(date.substr(8, 2));
        int hour = stoi(time.substr(0, 2));
        int minute = stoi(time.substr(3, 2));
        if (year < 1970 || year > 9999 || month < 1 || month > 12 || hour > 23 || minute > 59) {
            throw invalid_argument("Invalid date or time.");
        }

        int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (is_leap(year)) {
            month_days[1] = 29;
        }
        if (day < 1 || day > month_days[month - 1]) {
            throw invalid_argument("Invalid calendar date.");
        }
        return days_since_1970(year, month, day) * 1440 + hour * 60 + minute;
    }

    string format_minute(long long minute) {
        time_t seconds = static_cast<time_t>(minute * 60);
        tm *calendar = gmtime(&seconds);

        if (calendar == nullptr) {
            throw runtime_error("Cannot format date/time.");
        }

        ostringstream output;
        output << put_time(calendar, "%Y-%m-%d %H:%M");
        return output.str();
    }

    string format_duration(int minutes) {
        return to_string(minutes / 60) + "h " + to_string(minutes % 60) + "m";
    }
}

RouteSearch::RouteSearch(Database &database) : db(database) {}

vector<vector<string>> RouteSearch::get_direct_routes(int from_station, int to_station) {
    string from = crud::id(from_station);
    string to = crud::id(to_station);
    if (from_station == to_station) {
        throw invalid_argument("Departure and arrival stations must differ.");
    }

    const string query =
        "SELECT r.id, r.number_route, a.station_order, b.station_order "
        "FROM route r "
        "JOIN route_stops a ON a.id_route = r.id AND a.id_station = " + from + " "
        "JOIN route_stops b ON b.id_route = r.id AND b.id_station = " + to + " "
        "WHERE a.station_order < b.station_order ORDER BY r.number_route";
    return crud::select(db.get_connection(), query);
}

void RouteSearch::show_direct_routes(int from_station, int to_station) {
    auto rows = get_direct_routes(from_station, to_station);

    cout << "\nDirect routes:\n";
    ui::print_table({"Route ID", "Route number", "From stop #", "To stop #"}, rows);
    cout << "Found: " << rows.size() << "\n";
}

vector<SearchOption> RouteSearch::find_routes(int from_station, int to_station, const string &date, const string &earliest_time, int max_transfers) {
    crud::id(from_station);
    crud::id(to_station);

    if (from_station == to_station) {
        throw invalid_argument("Departure and arrival stations must differ.");
    }
    if (max_transfers < 0 || max_transfers > 2) {
        throw invalid_argument("Maximum transfers must be between 0 and 2.");
    }

    long long requested = parse_departure(date, earliest_time);
    const long long horizon = requested + 48 * 60;
    const int transfer_buffer = 15;

    MYSQL *connection = db.get_connection();
    const string start_date_time = date + " " + earliest_time + ":00";

    const auto stop_rows = crud::select(connection,
        "SELECT rs.id_route, rs.id_station, s.name, rs.dist_prev_station "
        "FROM route_stops rs JOIN bus_station s ON s.id = rs.id_station "
        "ORDER BY rs.id_route, rs.station_order");

    map<int, vector<StopInfo>> route_stops;
    for (const auto &r : stop_rows) {
        int route_id = stoi(r[0]);
        double previous = route_stops[route_id].empty() ? 0.0 : route_stops[route_id].back().distance;
        route_stops[route_id].push_back({stoi(r[1]), r[2], previous + stod(r[3])});
    }

    const string trip_query =
        "SELECT t.id, t.id_route, r.number_route, "
        "TIMESTAMPDIFF(MINUTE, '1970-01-01 00:00:00', TIMESTAMP(t.date_dispatch, t.time_dispatch)), "
        "TIMESTAMPDIFF(MINUTE, '1970-01-01 00:00:00', TIMESTAMP(t.date_arrive, t.time_arrive)) "
        "FROM bus_trip t JOIN route r ON r.id = t.id_route "
        "WHERE TIMESTAMP(t.date_arrive, t.time_arrive) >= '" + start_date_time + "' "
        "AND TIMESTAMP(t.date_dispatch, t.time_dispatch) < DATE_ADD('" + start_date_time + "', INTERVAL 48 HOUR)";
    const auto trips = crud::select(connection, trip_query);

    map<int, vector<SearchLeg>> outgoing;
    for (const auto &trip : trips) {
        int trip_id = stoi(trip[0]);
        int route_id = stoi(trip[1]);
        const auto found = route_stops.find(route_id);
        if (found == route_stops.end() || found->second.size() < 2) continue;
        const auto &stops = found->second;
        double total_distance = stops.back().distance;
        if (total_distance <= 0.0) continue;

        long long trip_start = stoll(trip[3]);
        long long trip_end = stoll(trip[4]);
        if (trip_end <= trip_start) continue;
        long long duration = trip_end - trip_start;

        vector<long long> times;
        for (const auto &stop : stops) {
            times.push_back(trip_start + llround(duration * stop.distance / total_distance));
        }
        times.front() = trip_start;
        times.back() = trip_end;

        for (size_t i = 0; i < stops.size(); ++i) {
            for (size_t j = i + 1; j < stops.size(); ++j) {
                if (times[j] <= times[i] || times[j] > horizon || times[i] < requested - 48 * 60) continue;
                SearchLeg leg{};
                leg.trip_id = trip_id;
                leg.route_number = trip[2];
                leg.from_station = stops[i].id;
                leg.to_station = stops[j].id;
                leg.from_name = stops[i].name;
                leg.to_name = stops[j].name;
                leg.departure_minute = times[i];
                leg.arrival_minute = times[j];
                leg.departure = format_minute(times[i]);
                leg.arrival = format_minute(times[j]);
                outgoing[leg.from_station].push_back(leg);
            }
        }
    }

    for (auto &entry : outgoing) {
        sort(entry.second.begin(), entry.second.end(), [](const SearchLeg &a, const SearchLeg &b) {
            return a.departure_minute < b.departure_minute;
        });
    }

    vector<SearchOption> results;
    vector<SearchLeg> path;
    set<int> visited = {from_station};

    function<void(int)> search = [&](int station) {
        if (static_cast<int>(path.size()) >= max_transfers + 1) return;
        auto it = outgoing.find(station);
        if (it == outgoing.end()) return;

        long long available = path.empty() ? requested : path.back().arrival_minute + transfer_buffer;

        for (const auto &leg : it->second) {
            if (leg.departure_minute < available) continue;
            if (leg.departure_minute >= horizon) break;
            if (leg.arrival_minute > horizon) continue;
            if (!path.empty() && leg.trip_id == path.back().trip_id) continue;
            if (visited.count(leg.to_station)) continue;
            if (!path.empty() && leg.departure_minute - path.back().arrival_minute > 12 * 60) continue;

            path.push_back(leg);
            if (leg.to_station == to_station) {
                SearchOption option;
                option.legs = path;
                option.transfers = static_cast<int>(path.size()) - 1;
                option.duration_minutes = static_cast<int>(path.back().arrival_minute - path.front().departure_minute);
                results.push_back(option);
            } else {
                visited.insert(leg.to_station);
                search(leg.to_station);
                visited.erase(leg.to_station);
            }
            path.pop_back();
        }
    };

    search(from_station);

    sort(results.begin(), results.end(), [](const SearchOption &a, const SearchOption &b) {
        if (a.transfers != b.transfers) return a.transfers < b.transfers;
        if (a.legs.back().arrival_minute != b.legs.back().arrival_minute) {
            return a.legs.back().arrival_minute < b.legs.back().arrival_minute;
        }
        return a.duration_minutes < b.duration_minutes;
    });

    if (results.size() > 10) {
        results.resize(10);
    }

    return results;
}

void RouteSearch::show_routes(int from_station, int to_station, const string &date, const string &earliest_time, int max_transfers) {
    auto options = find_routes(from_station, to_station, date, earliest_time, max_transfers);
    cout << "\nConnections from station " << from_station << " to station " << to_station << " starting " << date << " " << earliest_time << ":\n";

    if (options.empty()) {
        cout << "No scheduled connections found in the next 48 hours.\n";
        return;
    }
    cout << "Found " << options.size() << " option(s).\n";
    cout << "Allow at least 15 minutes for a transfer.\n";

    for (size_t i = 0; i < options.size(); ++i) {
        const auto &option = options[i];

        cout << "\nOption " << i + 1 << " | Transfers: " << option.transfers << " | Journey: " << format_duration(option.duration_minutes) << "\n";

        vector<vector<string>> rows;
        for (const auto &leg : option.legs) {
            rows.push_back({to_string(leg.trip_id), leg.route_number, leg.from_name, leg.to_name, leg.departure, leg.arrival});
        }

        ui::print_table({"Trip ID", "Route", "From", "To", "Departure*", "Arrival*"}, rows);
    }
}