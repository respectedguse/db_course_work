#include "transport.hpp"
#include "ui/table.hpp"
#include "crud_utils.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std;

Transport::Transport(Database &database) : db(database) {}

vector<vector<string>> Transport::get_all_transport() {
    const string query =
        "SELECT id, bus_name, type, license_plate, amount_places "
        "FROM transport ORDER BY id";
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Transport::get_transport_by_id(int id) {
    string id_str = crud::id(id);
    const string query =
        "SELECT id, bus_name, type, license_plate, amount_places "
        "FROM transport WHERE id = " + id_str;
    return crud::select(db.get_connection(), query);
}

void Transport::show_all_transport() {
    const string query = "SELECT id, bus_name, type, license_plate, amount_places FROM transport ORDER BY id";

    auto rows = crud::select(db.get_connection(), query);

    cout << "All Transport:\n";
    ui::print_table({"ID", "Model", "Type", "License plate", "Capacity"}, rows);
    cout << "\nTotal Records: " << rows.size() << endl;
}

void Transport::find_transport_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, bus_name, type, license_plate, amount_places FROM transport WHERE id = " + id_str;

    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "\nNo transport found with ID " << id << ".\n";
        return;
    }

    cout << "\nTransport information for ID " << id << ":\n";
    ui::print_table({"ID", "Model", "Type", "License plate", "Capacity"}, rows);
}

void Transport::validate_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    crud::text(bus_name, 100, "Bus name");

    if (type != "BUS" && type != "MINIBUS") {
        throw invalid_argument("Type must be BUS or MINIBUS.");
    }

    crud::text(license_plate, 20, "License plate");

    if (capacity <= 0 || capacity > 100) {
        throw invalid_argument("Capacity must be between 1 and 100.");
    }
}

void Transport::add_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    validate_transport(bus_name, type, license_plate, capacity);
    
    const string query = "INSERT INTO transport (bus_name, type, license_plate, amount_places) VALUES (?, ?, ?, ?)";
    auto change = crud::write(db.get_connection(), query, {bus_name, type, license_plate, to_string(capacity)});

    cout << "Transport added successfully! ID: " << change.id << endl;
}

void Transport::update_transport(int id, const string &bus_name, const string &type, const string &license_plate, int capacity) {
    string id_str = crud::id(id);    
    validate_transport(bus_name, type, license_plate, capacity);

    const string query = 
        "UPDATE transport SET bus_name = ?, type = ?, license_plate = ?, amount_places = ? "
        "WHERE id = ? AND NOT EXISTS ("
        "SELECT 1 FROM bus_trip JOIN ticket ON ticket.id_trip = bus_trip.id "
        "WHERE bus_trip.id_transport = transport.id "
        "AND ticket.ticket_status IN ('BOOKED', 'SOLD') AND ticket.place_number > ?)";

     auto change = crud::write(db.get_connection(), query, {bus_name, type, license_plate, to_string(capacity), id_str, to_string(capacity)});

    if (change.affected == 0) {
        cout << "No changes: ID not found, values unchanged, or capacity conflicts with tickets.\n";
    } else {
        cout << "Transport updated successfully!" << endl;
    }
}

void Transport::delete_transport(int id) {
    string id_str = crud::id(id);

    string query = "DELETE FROM transport WHERE id = ? AND NOT EXISTS (SELECT 1 FROM bus_trip WHERE id_transport = transport.id)";
    auto change = crud::write(db.get_connection(), query, {id_str});

    if (change.affected == 0) {
        cout << "Transport not found or assigned to existing trips." << endl;
    } else {
        cout << "Transport deleted successfully." << endl;
    }
}
