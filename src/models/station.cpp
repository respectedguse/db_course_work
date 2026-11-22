#include "station.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <memory>

using namespace std;

static size_t text_width(const string &str) {
    size_t count = 0;
    for (unsigned char c : str) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

Station::Station(Database &database) : db(database) {}

void Station::print_stations(MYSQL_RES *result) {
    array<string, 4> headers = {"ID", "Name", "Address", "Phone Number"};
    array<size_t, 4> widths{};
    vector<array<string, 4>> rows;

    for (size_t i = 0; i < headers.size(); ++i) {
        widths[i] = text_width(headers[i]);
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(result)) != nullptr) {
        array<string, 4> values;
        for (size_t i = 0; i < values.size(); ++i) {
            values[i] = row[i] ? row[i] : "NULL";
            widths[i] = max(widths[i], text_width(values[i]));
        }
        rows.push_back(values);
    }

    auto print_line = [&]() {
        cout << '+';
        for (size_t width : widths) {
            cout << string(width + 2, '-') << '+';
        }
        cout << '\n';
    };

    auto print_row = [&](const array<string, 4> &values) {
        print_line();
        cout << '|';
        for (size_t i = 0; i < values.size(); ++i) {
            cout << ' ' << values[i] << string(widths[i] - text_width(values[i]), ' ') << " |";
        }
        cout << '\n';
    };

    print_row(headers);
    for (const auto &values : rows) {
        print_row(values);
    }
    print_line();
}

void Station::show_all_stations() {
    MYSQL *connection = db.get_connection();
    const char *sql_query = "SELECT id, name, address, phone_number FROM bus_station ORDER BY id";

    if (mysql_query(connection, sql_query) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);
    if (!result) {
        throw runtime_error(mysql_error(connection));
    }

    cout <<"\nAll Stations:\n";
    print_stations(result.get());
    cout << "\nTotal records: " << mysql_num_rows(result.get()) << endl;
}

void Station::find_station_by_id(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();

    const string query = "SELECT id, name, address, phone_number FROM bus_station WHERE id = " + to_string(id);

    if (mysql_query(connection, query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);

    if (result == nullptr) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_num_rows(result.get()) == 0) {
        cout << "\nNo station found with ID " << id << ".\n";
        return;
    }


    cout << "\nStation information for ID " << id << ":\n";
    print_stations(result.get());
}

void Station::validate_station(const string &name, const string &address, const string &phone_number) {
    if (name.empty() || text_width(name) > 150) {
        throw invalid_argument("Station name must not be more than 150 characters.");
    }

    if (address.empty() || text_width(address) > 255) {
        throw invalid_argument("Address must not be more than 255 characters.");
    }

    if (phone_number.size() > 15) {
        throw invalid_argument("Incorrect phone number. Ex: +380xxxxxxxxx");
    }

    if (!phone_number.empty()) {
        if (phone_number.find_first_of("0123456789") == string::npos || phone_number.find_first_not_of("0123456789+()- ") != string::npos) {
            throw invalid_argument("Invalid phone number.");
        }
    }
}

static my_ulonglong save_station(MYSQL *connection, const string &query, const string &name, const string &address, const string &phone_number, int id = 0) {
    unique_ptr<MYSQL_STMT, decltype(&mysql_stmt_close)> stmt(mysql_stmt_init(connection), mysql_stmt_close);
    if (!stmt) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_stmt_prepare(stmt.get(), query.c_str(), query.size()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    MYSQL_BIND params[4] = {};
    const string *values[] = {&name, &address, &phone_number};
    unsigned long lengths[3] = {};
    for (int i = 0; i < 3; ++i) {
        lengths[i] = values[i]->size();
        params[i].buffer_type = MYSQL_TYPE_STRING;
        params[i].buffer = const_cast<char *>(values[i]->c_str());
        params[i].buffer_length = lengths[i];
        params[i].length = &lengths[i];
    }

    if (phone_number.empty()) {
        params[2].buffer_type = MYSQL_TYPE_NULL;
        params[2].buffer = nullptr;
    }

    params[3].buffer_type = MYSQL_TYPE_LONG;
    params[3].buffer = &id;

    if (mysql_stmt_bind_param(stmt.get(), params) != 0 || mysql_stmt_execute(stmt.get()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    if (id == 0) {
        return mysql_stmt_insert_id(stmt.get());
    }
    return mysql_stmt_affected_rows(stmt.get());
}

void Station::add_station(const string &name, const string &address, const string &phone_number) {
    validate_station(name, address, phone_number);
    
    MYSQL *connection = db.get_connection();
    const string sql_query = "INSERT INTO bus_station (name, address, phone_number) VALUES (?, ?, ?)";
    save_station(connection, sql_query, name, address, phone_number);

    cout << "Station added successfully! ID: " << mysql_insert_id(connection) << endl;
}

void Station::update_station(int id, const string &name, const string &address, const string &phone_number) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    validate_station(name, address, phone_number);

    MYSQL *connection = db.get_connection();
    const string sql_query = "UPDATE bus_station SET name = ?, address = ?, phone_number = ? WHERE id = ?";

    my_ulonglong affected = save_station(connection, sql_query, name, address, phone_number, id);
    if (affected == 0) {
        cout << "No changes: ID not found or values unchanged.\n";
    } else {
        cout << "Station updated successfully!" << endl;
    }
}

void Station::delete_station(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();
    string sql_query = "DELETE FROM bus_station WHERE id = " + to_string(id) +
                        " AND NOT EXISTS (SELECT 1 FROM route WHERE id_begin_station = bus_station.id OR id_end_station = bus_station.id)"
                        " AND NOT EXISTS (SELECT 1 FROM route_stops WHERE id_station = bus_station.id)"
                        " AND NOT EXISTS (SELECT 1 FROM ticket WHERE id_station_dispatch = bus_station.id OR id_station_arrive = bus_station.id)";
    if (mysql_query(connection, sql_query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }
    if (mysql_affected_rows(connection) == 0) {
        cout << "Station not found or used in existing trips or tickets." << endl;
    } else {
        cout << "Station deleted successfully." << endl;
    }
}
