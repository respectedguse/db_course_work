#include "trip.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <iostream>

using namespace std;

static void digits(const string &value, char separator, size_t first, size_t second) {
    for (size_t i = 0; i < value.size(); ++i) {
        if (i == first || i == second) {
            if (value[i] != separator) {
                throw invalid_argument("Incorrect date/time format.");
            }
        } else if (value[i] < '0' || value[i] > '9') {
            throw invalid_argument("Incorrect date/time format.");
        }
    }
}

static void validate_date(const string &date) {
    if (date.size() != 10) {
        throw invalid_argument("Use date format YYYY-MM-DD.");
    }

    digits(date, '-', 4, 7);
    
    int year = stoi(date.substr(0, 4));
    int month = stoi(date.substr(5, 2));
    int day = stoi(date.substr(8, 2));
    if (year < 1000 || month < 1 || month > 12) {
        throw invalid_argument("Invalid date.");
    }

    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        days[1] = 29;
    }
    if (day < 1 || day > days[month - 1]) {
        throw invalid_argument("Invalid date.");
    }
}

static string normalize_time(string time) {
    if (time.size() == 5) {
        time += ":00";
    }
    if (time.size() != 8) {
        throw invalid_argument("Use time format HH:MM or HH:MM:SS");
    }

    digits(time, ':', 2, 5);
    if (stoi(time.substr(0, 2)) > 23 || stoi(time.substr(3, 2)) > 59 || stoi(time.substr(6, 2)) > 59) {
        throw invalid_argument("Invalid time.");
    }

    return time;
}

Trip::Trip(Database &database) : db(database) {}

void Trip::show_all_trips() {
    string const query = 
            "SELECT t.id, r.number_route, v.license_plate, CONCAT(d.surname, ' ', d.name), "
            "t.date_dispatch, t.time_dispatch, t.date_arrive, t.time_arrive "
            "FROM bus_trip t JOIN route r ON r.id = t.id_route "
            "JOIN transport v ON v.id = t.id_transport JOIN driver d ON d.id = t.id_driver "
            " ORDER BY t.date_dispatch, t.time_dispatch, t.id";
    auto rows = crud::select(db.get_connection(), query);

    cout << "\nAll Trip Records:\n";
    ui::print_table({"ID", "Route", "License plate", "Driver", "Departure date", "Departure time", "Arrival date", "Arrival time"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Trip::find_trip_by_id(int id) {
    string id_str = crud::id(id);
    string const query = 
            "SELECT t.id, r.number_route, v.license_plate, CONCAT(d.surname, ' ', d.name), "
            "t.date_dispatch, t.time_dispatch, t.date_arrive, t.time_arrive "
            "FROM bus_trip t JOIN route r ON r.id = t.id_route "
            "JOIN transport v ON v.id = t.id_transport JOIN driver d ON d.id = t.id_driver "
            "WHERE t.id = " + id_str;
    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "Trip not found.\n";
    } else {
        ui::print_table({"ID", "Route", "License plate", "Driver", "Departure date", "Departure time", "Arrival date", "Arrival time"}, rows);
    }
}

void Trip::show_trips_by_route(int id_route) {
    string id_str = crud::id(id_route);
    string const query = 
            "SELECT t.id, r.number_route, v.license_plate, CONCAT(d.surname, ' ', d.name), "
            "t.date_dispatch, t.time_dispatch, t.date_arrive, t.time_arrive "
            "FROM bus_trip t JOIN route r ON r.id = t.id_route "
            "JOIN transport v ON v.id = t.id_transport JOIN driver d ON d.id = t.id_driver "
            "WHERE t.id_route = " + id_str + " "
            "ORDER BY t.date_dispatch, t.time_dispatch";
    auto rows = crud::select(db.get_connection(), query);

    ui::print_table({"ID", "Route", "License plate", "Driver", "Departure date", "Departure time", "Arrival date", "Arrival time"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Trip::show_trips_by_date(const string &date) {
    validate_date(date);

    string const query = 
            "SELECT t.id, r.number_route, v.license_plate, CONCAT(d.surname, ' ', d.name), "
            "t.date_dispatch, t.time_dispatch, t.date_arrive, t.time_arrive "
            "FROM bus_trip t JOIN route r ON r.id = t.id_route "
            "JOIN transport v ON v.id = t.id_transport JOIN driver d ON d.id = t.id_driver "
            "WHERE t.date_dispatch = '" + date + "' "
            "ORDER BY t.time_dispatch";
    auto rows = crud::select(db.get_connection(), query);
    ui::print_table({"ID", "Route", "License plate", "Driver", "Departure date", "Departure time", "Arrival date", "Arrival time"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

static void validate_resources(MYSQL *connection, const string &route, const string &transport, const string &driver, const string &start, const string &end, int exclude_id) {
    crud::require_row(crud::select(connection, "SELECT id FROM route WHERE id = " + route + " FOR UPDATE"), "Route not found.");
    crud::require_row(crud::select(connection, "SELECT id FROM transport WHERE id = " + transport + " FOR UPDATE"), "Transport not found.");
    crud::require_row(crud::select(connection, "SELECT id FROM driver WHERE id = " + driver + " FOR UPDATE"), "Driver not found.");
    
    string query = 
        "SELECT id FROM bus_trip WHERE (id_transport = " + transport + " OR id_driver = " + driver + ")"
        " AND TIMESTAMP(date_dispatch, time_dispatch) < '" + end + "'"
        " AND TIMESTAMP(date_arrive, time_arrive) > '" + start + "'";
    if (exclude_id != 0) {
        query += " AND id != " + to_string(exclude_id); 
    }
    if (crud::exists(connection, query + " LIMIT 1")) {
        throw runtime_error("Transport or driver is already assigned to an overlapping trip.");
    }
}

static void save_trip(MYSQL *connection, int id, int id_route, int id_transport, int id_driver, const string &date_dispatch, const string &time_dispatch, const string &date_arrive, const string &time_arrive) {
    string route = crud::id(id_route);
    string transport = crud::id(id_transport); 
    string driver = crud::id(id_driver);
    validate_date(date_dispatch); 
    validate_date(date_arrive);
    string departure = normalize_time(time_dispatch);
    string arrival = normalize_time(time_arrive);
    string start = date_dispatch + " " + departure;
    string end = date_arrive + " " + arrival;
    if (start >= end) {
        throw invalid_argument("Arrival must be later than departure.");
    }

    crud::Transaction tx(connection);
    if (id != 0) {
        string key = crud::id(id);
        crud::require_row(crud::select(connection, "SELECT id FROM bus_trip WHERE id = " + key + " FOR UPDATE"), "Trip not found.");
        if (crud::exists(connection, "SELECT id FROM ticket WHERE id_trip = " + key + " LIMIT 1")) {
            throw runtime_error("Cannot change a trip with existing tickets.");
        }
    }

    validate_resources(connection, route, transport, driver, start, end, id);
    vector<string> values = {route, transport, driver, date_dispatch, departure, date_arrive, arrival};
    crud::Change result{};
    if (id == 0) {
        result = crud::write(connection, "INSERT INTO bus_trip (id_route, id_transport, id_driver, date_dispatch, time_dispatch, date_arrive, time_arrive) VALUES (?, ?, ?, ?, ?, ?, ?)", values);
    } else {
        values.push_back(to_string(id));
        result = crud::write(connection, "UPDATE bus_trip SET id_route = ?, id_transport = ?, id_driver = ?, date_dispatch = ?, time_dispatch = ?, date_arrive = ?, time_arrive = ? WHERE id = ?", values);
    }
    
    tx.commit();
    
    if (id == 0) {
        cout << "Trip added successfully. ID: " << result.id << '\n';
    } else {
        cout << (result.affected ? "Trip updated successfully.\n" : "No changes.\n");
    }
}

void Trip::add_trip(int id_route, int id_transport, int id_driver, const string &date_dispatch, const string &time_dispatch, const string &date_arrive, const string &time_arrive) {
    save_trip(db.get_connection(), 0, id_route, id_transport, id_driver, date_dispatch, time_dispatch, date_arrive, time_arrive);
}

void Trip::update_trip(int id, int id_route, int id_transport, int id_driver, const string &date_dispatch, const string &time_dispatch, const string &date_arrive, const string &time_arrive) {
    crud::id(id);
    save_trip(db.get_connection(), id, id_route, id_transport, id_driver, date_dispatch, time_dispatch, date_arrive, time_arrive);
}

void Trip::delete_trip(int id) {
    auto result = crud::write(db.get_connection(), "DELETE FROM bus_trip WHERE id = ? AND NOT EXISTS (SELECT 1 FROM ticket WHERE id_trip = bus_trip.id)", {crud::id(id)});
    cout << (result.affected ? "Trip deleted successfully.\n" : "Trip not found or linked to tickets.\n");
}
