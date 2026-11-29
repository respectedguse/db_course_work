#include "station.hpp"
#include "ui/table.hpp"
#include "crud_utils.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <memory>

using namespace std;

Station::Station(Database &database) : db(database) {}

vector<vector<string>> Station::get_all_stations() {
    const string query = "SELECT id, name, address, phone_number FROM bus_station ORDER BY id";
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Station::get_station_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, name, address, phone_number FROM bus_station WHERE id = " + id_str;
    return crud::select(db.get_connection(), query);
}

void Station::show_all_stations() {
    const string query = "SELECT id, name, address, phone_number FROM bus_station ORDER BY id";

    auto rows = crud::select(db.get_connection(), query);

    cout <<"\nAll Stations:\n";
    ui::print_table({"ID", "Name", "Address", "Phone Number"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Station::find_station_by_id(int id) {
    string id_string = crud::id(id);
    const string query = "SELECT id, name, address, phone_number FROM bus_station WHERE id = " + to_string(id);

    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "\nNo station found with ID " << id << ".\n";
        return;
    }

    cout << "\nStation information for ID " << id << ":\n";
     ui::print_table({"ID", "Name", "Address", "Phone Number"}, rows);
}

void Station::validate_station(const string &name, const string &address, const string &phone_number) {
    crud::text(name, 150, "Station name");
    crud::text(address, 255, "Address");

    if (!phone_number.empty()) {
        crud::phone(phone_number);
    }
}

void Station::add_station(const string &name, const string &address, const string &phone_number) {
    validate_station(name, address, phone_number);
    
    const string query = "INSERT INTO bus_station (name, address, phone_number) VALUES (?, ?, NULLIF(?, ''))";
    auto change = crud::write(db.get_connection(), query, {name, address, phone_number});

    cout << "Station added successfully! ID: " << change.id << endl;
}

void Station::update_station(int id, const string &name, const string &address, const string &phone_number) {
    string id_str = crud::id(id);
    validate_station(name, address, phone_number);

    const string query = "UPDATE bus_station SET name = ?, address = ?, phone_number = NULLIF(?, '') WHERE id = ?";
    auto change = crud::write(db.get_connection(), query, {name, address, phone_number, id_str});

    if (change.affected == 0) {
        cout << "No changes: ID not found or values unchanged.\n";
    } else {
        cout << "Station updated successfully!" << endl;
    }
}

void Station::delete_station(int id) {
    string id_str = crud::id(id);
    string query = "DELETE FROM bus_station WHERE id = ?"
                        " AND NOT EXISTS (SELECT 1 FROM route WHERE id_begin_station = bus_station.id OR id_end_station = bus_station.id)"
                        " AND NOT EXISTS (SELECT 1 FROM route_stops WHERE id_station = bus_station.id)"
                        " AND NOT EXISTS (SELECT 1 FROM ticket WHERE id_station_dispatch = bus_station.id OR id_station_arrive = bus_station.id)";
    auto change = crud::write(db.get_connection(), query, {id_str});

    
    if (change.affected == 0) {
        cout << "Station not found or used in existing trips or tickets." << endl;
    } else {
        cout << "Station deleted successfully." << endl;
    }
}
