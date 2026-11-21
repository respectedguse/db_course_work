#include "database.hpp"
#include <stdexcept>

Database::Database(const std::string& user, const std::string& password) {

    connection = mysql_init(nullptr);

    if (connection == nullptr) {
        throw std::runtime_error("Failed to initialize MariaDB");
    }

    if (mysql_real_connect(connection, "localhost", user.c_str(), password.c_str(), "bus_station", 3306, nullptr, 0) == nullptr) {
        std::string error = mysql_error(connection);
        mysql_close(connection);
        throw std::runtime_error(error);
    }

    if (mysql_set_character_set(connection, "utf8mb4") != 0) {
        std::string error = mysql_error(connection);
        mysql_close(connection);
        throw std::runtime_error(error);
    }
}

Database::~Database() {
    mysql_close(connection);
}

MYSQL* Database::get_connection() {
    return connection;
}