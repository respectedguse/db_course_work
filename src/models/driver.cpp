#include "driver.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <memory>

using namespace std;

static size_t text_width(const string &text) {
    size_t width = 0;
    for (unsigned char ch : text) {
        if ((ch & 0xC0) != 0x80) {
            ++width;
        }
    }
    return width;
}

Driver::Driver(Database &database) : db(database) {}

void Driver::print_drivers(MYSQL_RES *result) {
    array<string, 3> headers = {"ID", "Surname", "Name"};
    array<size_t, 3> widths{};
    vector<array<string, 3>> rows;

    for (size_t i = 0; i < headers.size(); ++i) {
        widths[i] = text_width(headers[i]);
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(result)) != nullptr) {
        array<string, 3> values;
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

    auto print_row = [&](const array<string, 3> &values) {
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

void Driver::show_all_drivers() {
    MYSQL *connection = db.get_connection();
    const char *query = "SELECT id, surname, name FROM driver ORDER BY id";

    if (mysql_query(connection, query) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);
    if (!result) {
        throw runtime_error(mysql_error(connection));
    }

    cout << "\nAll drivers:\n";
    print_drivers(result.get());
    cout << "\nTotal records: " << mysql_num_rows(result.get()) << endl;
}

void Driver::find_driver_by_id(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();
    string query = "SELECT id, surname, name FROM driver WHERE id = " + to_string(id);
    if (mysql_query(connection, query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(mysql_store_result(connection), mysql_free_result);
    if (!result) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_num_rows(result.get()) == 0) {
        cout << "\nNo driver found with ID " << id << ".\n";
        return;
    }

    cout << "Driver information for ID " << id << ":\n";
    print_drivers(result.get());
}

static my_ulonglong save_driver(MYSQL *connection, const string &query, const string &surname, const string &name, int id = 0) {
    unique_ptr<MYSQL_STMT, decltype(&mysql_stmt_close)> stmt(mysql_stmt_init(connection), mysql_stmt_close);
    if (!stmt) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_stmt_prepare(stmt.get(), query.c_str(), query.size()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    MYSQL_BIND params[3] = {};
    const string *values[] = {&surname, &name};
    unsigned long lengths[2] = {};

    for (int i = 0; i < 2; ++i) {
        lengths[i] = values[i]->size();
        params[i].buffer_type = MYSQL_TYPE_STRING;
        params[i].buffer = const_cast<char *>(values[i]->c_str());
        params[i].buffer_length = lengths[i];
        params[i].length = &lengths[i];
    }

    params[2].buffer_type = MYSQL_TYPE_LONG;
    params[2].buffer = &id;

    if (mysql_stmt_bind_param(stmt.get(), params) != 0 ||
        mysql_stmt_execute(stmt.get()) != 0) {
        throw runtime_error(mysql_stmt_error(stmt.get()));
    }

    if (id == 0) {
        return mysql_stmt_insert_id(stmt.get());
    }
    return mysql_stmt_affected_rows(stmt.get());
}

void Driver::validate_driver(const string &surname, const string &name) {
    if (surname.find_first_not_of(" \t\r\n") == string::npos || text_width(surname) > 100 || surname.find_first_of("\t\r\n") != string::npos) {
        throw invalid_argument("Surname must contain 1-100 characters on one line.");
    }
    if (name.find_first_not_of(" \t\r\n") == string::npos || text_width(name) > 100 || name.find_first_of("\t\r\n") != string::npos) {
        throw invalid_argument("Name must contain 1-100 characters on one line.");
    }
}

void Driver::add_driver(const std::string &surname, const std::string &name) {
    validate_driver(surname, name);

    MYSQL *connection = db.get_connection();
    const string sql_query = "INSERT INTO driver (surname, name) VALUES(?, ?)";
    my_ulonglong id = save_driver(connection, sql_query, surname, name);

    cout << "Driver added successfully. ID: " << id << "\n";
}

void Driver::update_driver(int id, const string &surname, const string &name) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }
    validate_driver(surname, name);

    MYSQL *connection = db.get_connection();
    const string sql_query = "UPDATE driver SET surname = ?, name = ? WHERE id = ?";
    my_ulonglong affected = save_driver(connection, sql_query, surname, name, id);

    if (affected == 0) {
        cout << "No changes: ID not found or values unchanged.\n";
    } else {
        cout << "Driver updated successfully.\n";
    }
}

void Driver::delete_driver(int id) {
    if (id <= 0) {
        throw invalid_argument("ID must be a positive integer.");
    }

    MYSQL *connection = db.get_connection();
    string sql_query = "DELETE FROM driver WHERE id = " + to_string(id) + " AND NOT EXISTS (SELECT 1 FROM bus_trip WHERE id_driver = driver.id)";
    if (mysql_query(connection, sql_query.c_str()) != 0) {
        throw runtime_error(mysql_error(connection));
    }

    if (mysql_affected_rows(connection) == 0) {
        cout << "Driver not found or assigned to existing trips.\n";
    } else {
        cout << "Driver deleted successfully.\n";
    }
}
