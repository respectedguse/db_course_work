#include "transport.hpp"

#include <iostream>
#include <iomanip>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std;

static size_t text_width(const string &str) {
    size_t count = 0;
    for (unsigned char c : str) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

Transport::Transport(Database &database) : db(database) {}

void Transport::show_all_transport() {
    MYSQL *connection = db.get_connection();

    const char *query = "SELECT * FROM transport ORDER BY id";

    if (mysql_query(connection, query) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    MYSQL_RES *result = mysql_store_result(connection);

    if (result == nullptr) {
        throw runtime_error(mysql_error(connection));
    }

    MYSQL_ROW row;

    cout << "\nAll Transport Records:\n";
    cout << string(82, '-') << endl;

    cout << left 
        << setw(6) << "ID" 
        << setw(30) << "Bus Name" 
        << setw(12) << "Type" 
        << setw(22) << "License Plate" 
        << setw(12) << "Capacity" << endl;
    
    cout << string(82, '-') << endl;

    while ((row = mysql_fetch_row(result)) != nullptr) {
        cout << left
            << setw(6) << (row[0] ? row[0] : "NULL")
            << setw(30) << (row[1] ? row[1] : "NULL")
            << setw(12) << (row[2] ? row[2] : "NULL")
            << setw(22) << (row[3] ? row[3] : "NULL")
            << setw(12) << (row[4] ? row[4] : "NULL") << endl;
    }

    cout << string(82, '-') << endl;

    cout << "\nTotal Records: " << mysql_num_rows(result) << endl;

    mysql_free_result(result);
}

void Transport::find_transport_by_id(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();

    const string query = "SELECT * FROM transport WHERE id = " + to_string(id);

    if (mysql_query(connection, query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    MYSQL_RES *result = mysql_store_result(connection);

    if (result == nullptr) {
        throw runtime_error(mysql_error(connection));
    }

    MYSQL_ROW row = mysql_fetch_row(result);

    if (row != nullptr) {
        cout << "\nTransport information for ID " << id << ":\n";
        cout << string(82, '-') << endl;
        cout << left 
            << setw(6) << "ID" 
            << setw(30) << "Bus Name" 
            << setw(12) << "Type" 
            << setw(22) << "License Plate" 
            << setw(12) << "Capacity" << endl;
        cout << string(82, '-') << endl;

        cout << left
            << setw(6) << (row[0] ? row[0] : "NULL")
            << setw(30) << (row[1] ? row[1] : "NULL")
            << setw(12) << (row[2] ? row[2] : "NULL")
            << setw(22) << (row[3] ? row[3] : "NULL")
            << setw(12) << (row[4] ? row[4] : "NULL") << endl;
        cout << string(82, '-') << endl;
    } else {
        cout << "\nNo transport found with ID " << id << ".\n";
    }

    mysql_free_result(result);
}

void Transport::validate_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    if (bus_name.empty() || text_width(bus_name) > 100) {
        throw invalid_argument("Bus name must not be more than 100 characters.");
    }

    if (type != "BUS" && type != "MINIBUS") {
        throw invalid_argument("Type must be BUS or MINIBUS.");
    }

    if (license_plate.empty() || text_width(license_plate) > 10) {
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

    if (mysql_stmt_bind_param(stmt.get(), params) != 0 ||
        mysql_stmt_execute(stmt.get()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }
    return mysql_stmt_affected_rows(stmt.get());
}

void Transport::add_transport(const string &bus_name, const string &type, const string &license_plate, int capacity) {
    validate_transport(bus_name, type, license_plate, capacity);
    
    MYSQL *connection = db.get_connection();
    const string sql_query = "INSERT INTO transport (bus_name, type, license_plate, amount_places) VALUES (?, ?, ?, ?)";
    save_transport(connection, sql_query, bus_name, type, license_plate, capacity);

    cout << "Transport added successfully! ID: " << mysql_insert_id(connection) << endl;
}

void Transport::update_transport(const string &bus_name, const string &type, const string &license_plate, int capacity, int id) {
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
        cout << "No changes: ID not found, values unchanges, or capacity conficts with tickets.\n";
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
