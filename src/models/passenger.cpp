#include "passenger.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <iostream>
#include <string>

using namespace std;

Passenger::Passenger(Database &database) : db(database) {}

vector<vector<string>> Passenger::get_all_passengers() {
    const string query = "SELECT id, surname, name, phone_number FROM passenger ORDER BY id";
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Passenger::get_passenger_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, surname, name, phone_number FROM passenger WHERE id = " + id_str;
    return crud::select(db.get_connection(), query);
}

vector<vector<string>> Passenger::get_passenger_by_phone(const string &phone_number) {
    crud::phone(phone_number);
    const string query =
        "SELECT id, surname, name, phone_number FROM passenger WHERE phone_number = " +
        crud::sql_text(phone_number);
    return crud::select(db.get_connection(), query);
}

void Passenger::show_all_passengers() {
    const string query = "SELECT id, surname, name, phone_number FROM passenger ORDER BY id";
    auto rows = crud::select(db.get_connection(), query);

    cout << "\nAll Passenger Records:\n";
    ui::print_table({"ID", "Surname", "Name", "Phone Number"}, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Passenger::find_passenger_by_id(int id) {
    string id_str = crud::id(id);
    const string query = "SELECT id, surname, name, phone_number FROM passenger WHERE id = " + id_str;
    auto rows = crud::select(db.get_connection(), query);

    if (rows.empty()) {
        cout << "Passenger not found.\n";
    } else {
        ui::print_table({"ID", "Surname", "Name", "Phone Number"}, rows);
    }
}

void Passenger::find_passenger_by_phone(const string &phone_number) {
    crud::phone(phone_number);
    const string query = "SELECT id, surname, name, phone_number FROM passenger WHERE phone_number = " + crud::sql_text(phone_number);
    auto rows = crud::select(db.get_connection(), query);
    
    if (rows.empty()) {
        cout << "Passenger not found.\n";
    } else {
        ui::print_table({"ID", "Surname", "Name", "Phone Number"}, rows);
    }
}

static void validate_passenger(const string &surname, const string &name, const string &phone_number) {
    crud::text(surname, 100, "Surname");
    crud::text(name, 100, "Name");
    crud::phone(phone_number);
} 

void Passenger::add_passenger(const string &surname, const string &name, const string &phone_number) {
    validate_passenger(surname, name, phone_number);

    const string query = "INSERT INTO passenger(surname, name, phone_number) VALUES (?, ?, ?)";
    auto change = crud::write(db.get_connection(), query, {surname, name, phone_number});
    cout << "Passenger added successfully. ID: " << change.id << endl;
}

void Passenger::update_passenger(int id, const string &surname, const string &name, const string &phone_number) {
    string id_str = crud::id(id);
    validate_passenger(surname, name, phone_number);

    const string query = "UPDATE passenger SET surname = ?, name = ?, phone_number = ? WHERE id = ?";
    auto change = crud::write(db.get_connection(), query, {surname, name, phone_number, id_str});

    if (change.affected == 0) {
        cout << "ID not found or values unchanged.\n";
    } else {
        cout << "Passenger updated successfully.\n";
    }
}

void Passenger::delete_passenger(int id) {
    string id_str = crud::id(id);
    const string query = "DELETE FROM passenger WHERE id = ? AND NOT EXISTS (SELECT 1 FROM ticket WHERE id_passenger = passenger.id)";
    auto change = crud::write(db.get_connection(), query, {id_str});

if (change.affected == 0) {
        cout << "Passenger not found or linked to tickets.\n";
    } else {
        cout << "Passenger deleted successfully.\n";
    }
}
 