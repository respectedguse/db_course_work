#include "route.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <iostream>
#include <set>
#include <cmath>
#include <stdexcept>

using namespace std;

Route::Route(Database &database) : db(database) {}

vector<vector<string>> Route::get_all_routes() {
    const string query =
        "SELECT r.id, r.number_route, a.name, b.name FROM route r "
        "JOIN bus_station a ON a.id = r.id_begin_station "
        "JOIN bus_station b ON b.id = r.id_end_station "
        "ORDER BY r.id";
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Route::get_route_by_id(int id) {
    string id_str = crud::id(id);
    const string query =
        "SELECT r.id, r.number_route, a.name, b.name FROM route r "
        "JOIN bus_station a ON a.id = r.id_begin_station "
        "JOIN bus_station b ON b.id = r.id_end_station "
        "WHERE r.id = " + id_str;
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Route::get_route_stops_table(int id) {
    string id_str = crud::id(id);
    const string query =
        "SELECT s.station_order, s.id_station, b.name, s.dist_prev_station "
        "FROM route_stops s JOIN bus_station b ON b.id = s.id_station "
        "WHERE s.id_route = " + id_str + " ORDER BY s.station_order";
    return crud::select(db.get_connection(), query);
}

vector<RouteStop> Route::get_route_stops(int id) {
    string id_str = crud::id(id);
    auto rows = crud::select(
        db.get_connection(),
        "SELECT id_station, dist_prev_station FROM route_stops "
        "WHERE id_route = " + id_str + " ORDER BY station_order"
    );
    if (rows.empty()) {
        throw runtime_error("Route not found or has no stops.");
    }

    vector<RouteStop> stops;
    stops.reserve(rows.size());
    for (const auto &row : rows) {
        stops.push_back({stoi(row.at(0)), stod(row.at(1))});
    }
    return stops;
}

void Route::show_all_routes() {
    const string query = 
        "SELECT r.id, r.number_route, a.name, b.name FROM route r "
        "JOIN bus_station a ON a.id = r.id_begin_station "
        "Join bus_station b ON b.id = r.id_end_station "
        "ORDER BY r.id";
    auto rows = crud::select(db.get_connection(), query);

    cout <<"\nAll Route Records:\n";
    ui::print_table({"ID", "Route Number", "Departure", "Arrival"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Route::find_route_by_id(int id) {
    string id_str = crud::id(id);
    const string query = 
        "SELECT r.id, r.number_route, a.name, b.name FROM route r "
        "JOIN bus_station a ON a.id = r.id_begin_station "
        "Join bus_station b on b.id = r.id_end_station "
        "WHERE r.id = " + id_str;
    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "Route not found" << endl;
        return;
    } 

    ui::print_table({"ID", "Route Number", "Departure", "Arrival"}, rows);
    show_route_stops(id);
}

void Route::show_route_stops(int id) {
    string id_str = crud::id(id);
    const string query = 
            "SELECT s.station_order, s.id_station, b.name, s.dist_prev_station "
            "FROM route_stops s JOIN bus_station b ON b.id = s.id_station "
            "WHERE s.id_route = " + id_str + " ORDER BY s.station_order";
    auto rows = crud::select(db.get_connection(), query);

    cout <<"\nRoute Stops:\n";
    ui::print_table({"Order", "Station ID", "Station", "Distance"}, rows);
}

static void validate_route(const string &number_route, const vector<RouteStop> &stops) {
    crud::text(number_route, 20, "Route number");

    if (stops.size() < 2 || stops.size() > 100) {
        throw invalid_argument("Route must contain 2 - 100 stations.");
    }

    set<int> used;
    for (size_t i = 0; i < stops.size(); ++i) {
        crud::id(stops[i].id_station);
        if (!used.insert(stops[i].id_station).second) {
            throw invalid_argument("A station cannot occur twice on the same route.");
        }
        crud::decimal(stops[i].dist_prev_station, 99999, "Distance");
        if ((i == 0 && stops[i].dist_prev_station != 0) || (i != 0 && stops[i].dist_prev_station < 0.01)) {
            throw invalid_argument("First distance must be zero. Other distances must be positive.");
        }
    }
}

static void insert_stops(MYSQL *connection, const string &id, const vector<RouteStop> &stops) {
    for (size_t i = 0; i < stops.size(); ++i) {
        const string query = "INSERT INTO route_stops (id_route, id_station, station_order, dist_prev_station) VALUES (?, ?, ?, ?)";
        crud::write(connection, query, {id, to_string(stops[i].id_station), to_string(i + 1), crud::decimal(stops[i].dist_prev_station, 99999, "Distance")});
    }
}

void Route::add_route(const string &number_route, const vector<RouteStop> &stops) {
    validate_route(number_route, stops);
    
    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);

    const string query = "INSERT INTO route (number_route, id_begin_station, id_end_station) VALUES (?, ?, ?)";
    auto change = crud::write(connection, query, {number_route, to_string(stops.front().id_station), to_string(stops.back().id_station)});
    insert_stops(connection, to_string(change.id), stops);
    tx.commit();
    
    cout << "Route added successfully. ID: " << change.id << endl;
}

void Route::update_route(int id, const string &number_route, const vector<RouteStop> &stops) {
    string id_str = crud::id(id);
    validate_route(number_route, stops);

    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);
    crud::require_row(crud::select(connection, "SELECT id FROM route WHERE id = " + id_str + " FOR UPDATE"), "Route not found");

    if (crud::exists(connection, "SELECT id FROM bus_trip WHERE id_route = " + id_str + " LIMIT 1")) {
        auto saved = crud::select(connection, "SELECT id_station, dist_prev_station FROM route_stops WHERE id_route = " + id_str + " ORDER BY station_order");
        bool same = saved.size() == stops.size();

        for (size_t i = 0; same && i < saved.size(); ++i) {
            same = saved[i][0] == to_string(stops[i].id_station) && abs(stod(saved[i][1]) - stops[i].dist_prev_station) < 0.00001;
        }

        if (!same) {
            throw runtime_error("Cannot change stops of a route with existing trips.");
        }

        crud::write(connection, "UPDATE route SET number_route = ? WHERE id = ?", {number_route, id_str});
    } else {
        crud::write(connection, "UPDATE route SET number_route = ?, id_begin_station = ?, id_end_station = ? WHERE id = ?", 
            {number_route, to_string(stops.front().id_station), to_string(stops.back().id_station), id_str});
        crud::write(connection, "DELETE FROM route_stops WHERE id_route = ?", {id_str});
        insert_stops(connection, id_str, stops);
    }

    tx.commit();

    cout << "Route updated successfully." << endl;
}

void Route::delete_route(int id) {
    string id_str = crud::id(id);

    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);
    crud::require_row(crud::select(connection, "SELECT id FROM route WHERE id =  " + id_str + " FOR UPDATE"), "Route not found");

    if (crud::exists(connection, "SELECT id FROM bus_trip WHERE id_route = " + id_str + " LIMIT 1")) {
        throw runtime_error("Cannot delete a route with existing trips.");
    }

    crud::write(connection, "DELETE FROM route_stops WHERE id_route = ?", {id_str});
    crud::write(connection, "DELETE FROM route WHERE id = ?", {id_str});
    tx.commit();

    cout << "Route deleted successfully." << endl;
}
