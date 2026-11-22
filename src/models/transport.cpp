#include "transport.hpp"
#include "ui/table.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std;

Transport::Transport(Database &database) : db(database) {}

void Transport::show_all_transport() {
    MYSQL *connection = db.get_connection();

    const char *query = "SELECT id, bus_name, type, license_plate, amount_places FROM transport ORDER BY id";

    if (mysql_query(connection, query) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);

    if (result == nullptr) {
        throw runtime_error(mysql_error(connection));
    }

    cout << "All Transport:\n";
    ui::print_mysql_table(result.get(), {"ID", "Model", "Type", "License plate", "Capacity"});
    cout << "\nTotal Records: " << mysql_num_rows(result.get()) << endl;
}

void Transport::find_transport_by_id(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();

    const string query = "SELECT id, bus_name, type, license_plate, amount_places FROM transport WHERE id = " + to_string(id);

    if (mysql_query(connection, query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);


    if (result == nullptr) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_num_rows(result.get()) == 0) {
        cout << "\nNo transport found with ID " << id << ".\n";
        return;
    }

    cout << "\nTransport information for ID " << id << ":\n";
    ui::print_mysql_table(result.get(), {"ID", "Model", "Type", "License plate", "Capacity"});
}

void Transport::validate_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    if (bus_name.empty() || ui::text_width(bus_name) > 100) {
        throw invalid_argument("Bus name must not be more than 100 characters.");
    }

    if (type != "BUS" && type != "MINIBUS") {
        throw invalid_argument("Type must be BUS or MINIBUS.");
    }

    if (license_plate.empty() || ui::text_width(license_plate) > 10) {
        throw invalid_argument("Incorrect license plate. Ex: AA1234AA");
    }

    if (capacity <= 0 || capacity > 100) {
        throw invalid_argument("Capacity must be between 1 and 100.");
    }
}

static my_ulonglong save_transport(MYSQL *connection, const string &query, const string &bus_name, const string &type, const string &license_plate, int capacity, int id = 0) {
    unique_ptr<MYSQL_STMT, decltype(&mysql_stmt_close)> stmt(mysql_stmt_init(connection), mysql_stmt_close);
    if (!stmt) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_stmt_prepare(stmt.get(), query.c_str(), query.size()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    MYSQL_BIND params[6] = {};
    const string *values[] = {&bus_name, &type, &license_plate};
    unsigned long lengths[3] = {};
    for (int i = 0; i < 3; ++i) {
        lengths[i] = values[i]->size();
        params[i].buffer_type = MYSQL_TYPE_STRING;
        params[i].buffer = const_cast<char *>(values[i]->c_str());
        params[i].buffer_length = lengths[i];
        params[i].length = &lengths[i];
    }
    params[3].buffer_type = MYSQL_TYPE_LONG;
    params[3].buffer = &capacity;
    params[4].buffer_type = MYSQL_TYPE_LONG;
    params[4].buffer = &id;
    params[5].buffer_type = MYSQL_TYPE_LONG;
    params[5].buffer = &capacity;

    if (mysql_stmt_bind_param(stmt.get(), params) != 0 || mysql_stmt_execute(stmt.get()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    if (id == 0) {
        return mysql_stmt_insert_id(stmt.get());
    }

    return mysql_stmt_affected_rows(stmt.get());
}

void Transport::add_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    validate_transport(bus_name, type, license_plate, capacity);
    
    MYSQL *connection = db.get_connection();
    const string sql_query = "INSERT INTO transport (bus_name, type, license_plate, amount_places) VALUES (?, ?, ?, ?)";
    my_ulonglong id = save_transport(connection, sql_query, bus_name, type, license_plate, capacity);

    cout << "Transport added successfully! ID: " << id << endl;
}

void Transport::update_transport(int id, const string &bus_name, const string &type, const string &license_plate, int capacity) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }
    
    validate_transport(bus_name, type, license_plate, capacity);

    MYSQL *connection = db.get_connection();
    const string sql_query = 
        "UPDATE transport SET bus_name = ?, type = ?, license_plate = ?, amount_places = ? "
        "WHERE id = ? AND NOT EXISTS ("
        "SELECT 1 FROM bus_trip JOIN ticket ON ticket.id_trip = bus_trip.id "
        "WHERE bus_trip.id_transport = transport.id "
        "AND ticket.ticket_status IN ('BOOKED', 'SOLD') AND ticket.place_number > ?)";

    my_ulonglong affected = save_transport(connection, sql_query, bus_name, type, license_plate, capacity, id);
    if (affected == 0) {
        cout << "No changes: ID not found, values unchanged, or capacity conflicts with tickets.\n";
    } else {
        cout << "Transport updated successfully!" << endl;
    }
}

void Transport::delete_transport(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();
    string sql_query = "DELETE FROM transport WHERE id = " + to_string(id) + " AND NOT EXISTS (SELECT 1 FROM bus_trip WHERE id_transport = transport.id)";
    if (mysql_query(connection, sql_query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }
    if (mysql_affected_rows(connection) == 0) {
        cout << "Transport not found or assigned to existing trips." << endl;
    } else {
        cout << "Transport deleted successfully." << endl;
    }
}
