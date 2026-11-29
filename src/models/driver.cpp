#include "driver.hpp"
#include "ui/table.hpp"
#include "crud_utils.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <memory>

using namespace std;

Driver::Driver(Database &database) : db(database) {}

vector<vector<string>> Driver::get_all_drivers() {
    const char *query = "SELECT id, surname, name FROM driver ORDER BY id";
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Driver::get_driver_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, surname, name FROM driver WHERE id = " + id_str;
    return crud::select(db.get_connection(), query);
}

void Driver::show_all_drivers() {
    const char *query = "SELECT id, surname, name FROM driver ORDER BY id";
    auto rows = crud::select(db.get_connection(), query);

    cout << "\nAll drivers:\n";
    ui::print_table({"ID", "Surname", "Name"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Driver::find_driver_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, surname, name FROM driver WHERE id = " + id_str;
    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "\nNo driver found with ID " << id << endl;
        return;
    }

    cout << "Driver information for ID " << id << ":\n";
    ui::print_table({"ID", "Surname", "Name"}, rows);
}

void Driver::validate_driver(const string &surname, const string &name) {
    crud::text(surname, 100, "Surname");
    crud::text(name, 100, "Name");
}

void Driver::add_driver(const std::string &surname, const std::string &name) {
    validate_driver(surname, name);

    const string query = "INSERT INTO driver (surname, name) VALUES(?, ?)";
    auto change = crud::write(db.get_connection(), query, {surname, name});

    cout << "Driver added successfully. ID: " << change.id << "\n";
}

void Driver::update_driver(int id, const string &surname, const string &name) {
    string id_str = crud::id(id);
    validate_driver(surname, name);

    const string query = "UPDATE driver SET surname = ?, name = ? WHERE id = ?";
    auto change = crud::write(db.get_connection(), query, {surname, name, id_str});

    if (change.affected == 0) {
        cout << "No changes: ID not found or values unchanged.\n";
    } else {
        cout << "Driver updated successfully.\n";
    }
}

void Driver::delete_driver(int id) {
    string id_str = crud::id(id);
    
    const string query = "DELETE FROM driver WHERE id = ? AND NOT EXISTS (SELECT 1 FROM bus_trip WHERE id_driver = driver.id)";
    auto change = crud::write(db.get_connection(), query, {id_str});

    if (change.affected == 0) {
        cout << "Driver not found or assigned to existing trips.\n";
    } else {
        cout << "Driver deleted successfully.\n";
    }
}
