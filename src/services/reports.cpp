#include "reports.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace {
    class UsageStats {
    public:
        int trips = 0;
        int tickets = 0;
        double distance_km = 0.0;
        double passenger_km = 0.0;
        double seat_km = 0.0;
        long long driving_minutes = 0;
    };

    class RouteInfo {
    public:
        string number;
        map<int, double> station_km;
        double distance_km = 0.0;
    };

    class TripInfo {
    public:
        int route_id;
        int bus_id;
        int driver_id;
    };

    class ReportData {
    public:
        map<int, UsageStats> routes;
        map<int, UsageStats> buses;
        map<int, UsageStats> drivers;
        map<int, RouteInfo> route_info;
        map<int, string> bus_names;
        map<int, string> driver_names;
    };

    bool is_leap(int year) {
        return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    }

    void validate_date(const string &date) {
        if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
            throw invalid_argument("Date must have format YYYY-MM-DD.");
        }

        for (size_t i = 0; i < date.size(); ++i) {
            if (i == 4 || i == 7) continue;
            if (date[i] < '0' || date[i] > '9') {
                throw invalid_argument("Date must have format YYYY-MM-DD.");
            }
        }

        int year = stoi(date.substr(0, 4));
        int month = stoi(date.substr(5, 2));
        int day = stoi(date.substr(8, 2));
        if (year < 1970 || year > 2100 || month < 1 || month > 12) {
            throw invalid_argument("Invalid date.");
        }

        int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (is_leap(year)) {
            days[1] = 29;
        }
        if (day < 1 || day > days[month - 1]) {
            throw invalid_argument("Invalid date.");
        }
    }

    void validate_period(const string &from, const string &to) {
        validate_date(from);
        validate_date(to);
        if (from > to) {
            throw invalid_argument("Start date must not be later than end date.");
        }
    }

    string format_decimal(double value, int precision = 1) {
        ostringstream output;
        output.imbue(locale::classic());
        output << fixed << setprecision(precision) << value;
        return output.str();
    }

    string format_load_percent(const UsageStats &s) {
        return s.seat_km > 0.0 ? format_decimal(100.0 * s.passenger_km / s.seat_km) + "%" : "-";
    }

    long long parse_money_to_cents(const string &value) {
        size_t dot = value.find('.');
        if (dot == string::npos) {
            return stoll(value) * 100;
        }

        string fractional = value.substr(dot + 1);
        if (fractional.size() == 1) {
            fractional += '0';
        }

        return stoll(value.substr(0, dot)) * 100 + stoll(fractional.substr(0, 2));
    }

    string format_money(long long total_cents) {
        ostringstream out;
        out << (total_cents / 100) << '.' << setw(2) << setfill('0') << (total_cents % 100);
        return out.str();
    }

    void load_catalogs(MYSQL *connection, ReportData &data) {
        for (const auto &row : crud::select(connection, "SELECT id, number_route FROM route ORDER BY id")) {
            data.route_info[stoi(row[0])].number = row[1];
        }

        for (const auto &row : crud::select(connection, "SELECT id, bus_name, license_plate FROM transport ORDER BY id")) {
            data.bus_names[stoi(row[0])] = row[1] + " / " + row[2];
        }

        for (const auto &row : crud::select(connection, "SELECT id, surname, name FROM driver ORDER BY id")) {
            data.driver_names[stoi(row[0])] = row[1] + " " + row[2];
        }
    }

    void load_route_distances(MYSQL *connection, ReportData &data) {
        const string query =
            "SELECT id_route, id_station, dist_prev_station "
            "FROM route_stops ORDER BY id_route, station_order";

        for (const auto &row : crud::select(connection, query)) {
            int route_id = stoi(row[0]);
            int station_id = stoi(row[1]);
            auto &route = data.route_info[route_id];
            route.distance_km += stod(row[2]);
            route.station_km[station_id] = route.distance_km;
        }
    }

    map<int, TripInfo> aggregate_trips(MYSQL *connection, const string &from, const string &to, ReportData &data) {
        const string query =
            "SELECT t.id, t.id_route, t.id_transport, t.id_driver, v.amount_places, "
            "TIMESTAMPDIFF(MINUTE, TIMESTAMP(t.date_dispatch, t.time_dispatch), "
            "TIMESTAMP(t.date_arrive, t.time_arrive)) "
            "FROM bus_trip t JOIN transport v ON v.id = t.id_transport "
            "WHERE t.date_dispatch BETWEEN '" + from + "' AND '" + to + "'";

        map<int, TripInfo> trip_details;
        for (const auto &row : crud::select(connection, query)) {
            int id = stoi(row[0]);
            int route_id = stoi(row[1]);
            int bus_id = stoi(row[2]);
            int driver_id = stoi(row[3]);
            int capacity = stoi(row[4]);
            long long duration_minutes = stoll(row[5]);

            double distance = data.route_info[route_id].distance_km;
            if (distance <= 0.0) {
                throw runtime_error("A trip has a route with no valid stops.");
            }

            trip_details[id] = {route_id, bus_id, driver_id};

            for (UsageStats *stats : {&data.routes[route_id], &data.buses[bus_id], &data.drivers[driver_id]}) {
                ++stats->trips;
                stats->distance_km += distance;
                stats->seat_km += distance * capacity;
                stats->driving_minutes += duration_minutes;
            }
        }

        return trip_details;
    }

    void aggregate_sold_tickets(MYSQL *connection, const string &from, const string &to, const map<int, TripInfo> &trip_details, ReportData &data) {
        const string query =
            "SELECT k.id_trip, k.id_station_dispatch, k.id_station_arrive "
            "FROM ticket k JOIN bus_trip t ON t.id = k.id_trip "
            "WHERE k.ticket_status = 'SOLD' AND t.date_dispatch BETWEEN '" + from + "' AND '" + to + "'";

        for (const auto &row : crud::select(connection, query)) {
            int trip_id = stoi(row[0]);
            auto trip_it = trip_details.find(trip_id);
            if (trip_it == trip_details.end()) continue;

            const auto &trip = trip_it->second;
            const auto &route = data.route_info[trip.route_id];
            auto origin = route.station_km.find(stoi(row[1]));
            auto destination = route.station_km.find(stoi(row[2]));
            if (origin == route.station_km.end() || destination == route.station_km.end() || destination->second <= origin->second) {
                throw runtime_error("A sold ticket contains stations inconsistent with its route.");
            }

            double passenger_distance = destination->second - origin->second;
            for (UsageStats *stats : {&data.routes[trip.route_id], &data.buses[trip.bus_id], &data.drivers[trip.driver_id]}) {
                ++stats->tickets;
                stats->passenger_km += passenger_distance;
            }
        }
    }

    ReportData load_report_data(MYSQL *connection, const string &from, const string &to) {
        validate_period(from, to);

        ReportData data;
        load_catalogs(connection, data);
        load_route_distances(connection, data);
        auto trip_details = aggregate_trips(connection, from, to, data);
        aggregate_sold_tickets(connection, from, to, trip_details, data);
        return data;
    }
}

Reports::Reports(Database &database) : db(database) {}

CashReport Reports::get_cash_report(int year, int month) {
    if (year < 1970 || year > 9999 || month < 1 || month > 12) {
        throw invalid_argument("Invalid year or month.");
    }

    ostringstream start;
    start << year << '-' << setw(2) << setfill('0') << month << "-01";
    const string period = start.str();

    const string query =
        "SELECT t.sale_date, r.number_route, COUNT(*), SUM(t.ticket_price) "
        "FROM ticket t JOIN bus_trip b ON b.id = t.id_trip "
        "JOIN route r ON r.id = b.id_route "
        "WHERE t.ticket_status = 'SOLD' AND t.sale_date >= '" + period + "' "
        "AND t.sale_date < DATE_ADD('" + period + "', INTERVAL 1 MONTH) "
        "GROUP BY t.sale_date, r.number_route ORDER BY t.sale_date, r.number_route";

    CashReport report;
    report.period = period.substr(0, 7);
    report.rows = crud::select(db.get_connection(), query);

    long long total_cents = 0;
    for (const auto &row : report.rows) {
        report.tickets += stoll(row[2]);
        total_cents += parse_money_to_cents(row[3]);
    }
    report.total_uah = format_money(total_cents);
    return report;
}

RouteLoadReport Reports::get_route_load(const string &date_from, const string &date_to) {
    auto data = load_report_data(db.get_connection(), date_from, date_to);

    RouteLoadReport report;
    for (const auto &entry : data.route_info) {
        int route_id = entry.first;
        const UsageStats &s = data.routes[route_id];
        report.rows.push_back({ to_string(route_id), entry.second.number, to_string(s.trips), to_string(s.tickets), format_decimal(s.passenger_km), format_decimal(s.seat_km), format_load_percent(s) });
    }
    return report;
}

BusDriverLoadReport Reports::get_bus_driver_load(const string &date_from, const string &date_to) {
    auto data = load_report_data(db.get_connection(), date_from, date_to);

    BusDriverLoadReport report;
    for (const auto &entry : data.bus_names) {
        int id = entry.first;
        const UsageStats &s = data.buses[id];
        report.buses.push_back({ to_string(id), entry.second, to_string(s.trips), format_decimal(s.distance_km), to_string(s.tickets), format_load_percent(s) });
    }

    for (const auto &entry : data.driver_names) {
        int id = entry.first;
        const UsageStats &s = data.drivers[id];
        report.drivers.push_back({ to_string(id), entry.second, to_string(s.trips), format_decimal(s.driving_minutes / 60.0), format_decimal(s.distance_km), to_string(s.tickets), format_load_percent(s) });
    }
    return report;
}

void Reports::show_cash_report(int year, int month) {
    const auto report = get_cash_report(year, month);
    cout << "\nMONTHLY CASH REPORT: " << report.period << "\n";
    cout << "Based on sale date, not trip departure date. Only SOLD tickets.\n";
    ui::print_table({"Sale date", "Route", "Tickets sold", "Total UAH"}, report.rows);
    cout << "TOTAL: " << report.tickets << " ticket(s), " << report.total_uah << " UAH\n";
}

void Reports::show_route_load(const string &date_from, const string &date_to) {
    const auto report = get_route_load(date_from, date_to);
    cout << "\nROUTE LOAD REPORT: " << date_from << " to " << date_to << "\n";
    cout << "Load = SOLD passenger-km / available seat-km * 100%. BOOKED and CANCELLED excluded.\n";
    ui::print_table({"ID", "Route", "Trips", "Tickets", "Passenger-km", "Seat-km", "Load"}, report.rows);
}

void Reports::show_bus_driver_load(const string &date_from, const string &date_to) {
    const auto report = get_bus_driver_load(date_from, date_to);
    cout << "\nTRANSPORT AND DRIVER REPORT: " << date_from << " to " << date_to << "\n";
    cout << "Period is filtered by trip departure date; passenger counts include SOLD tickets only.\n";

    cout << "\nTransport utilization:\n";
    ui::print_table({"ID", "Transport / plate", "Trips", "Km driven", "Tickets", "Seat load"}, report.buses);

    cout << "\nDriver workload:\n";
    ui::print_table({"ID", "Driver", "Trips", "Driving hours", "Km driven", "Tickets", "Seat load"}, report.drivers);
}