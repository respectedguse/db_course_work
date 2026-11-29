#include "db_initializer.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <mysql.h>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
    namespace fs = std::filesystem;

    class ConnectionGuard {
    private:
        MYSQL *connection;

    public:
        explicit ConnectionGuard(MYSQL *conn) : connection(conn) {}

        ~ConnectionGuard() {
            if (connection != nullptr) {
                mysql_close(connection);
            }
        }

        ConnectionGuard(const ConnectionGuard &) = delete;
        ConnectionGuard &operator=(const ConnectionGuard &) = delete;

        MYSQL *get() const { return connection; }
    };

    fs::path find_sql_directory() {
        for (const auto &candidate : {fs::path("sql"), fs::path("../sql")}) {
            if (fs::exists(candidate / "scheme.sql") && fs::exists(candidate / "data.sql")) {
                return candidate;
            }
        }
        throw std::runtime_error("Cannot find sql/scheme.sql and sql/data.sql to initialize the database.");
    }

    std::string read_sql_file(const fs::path &path) {
        std::ifstream file(path);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open SQL file: " + path.string());
        }
        std::ostringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    bool database_is_initialized(MYSQL *conn) {
        const char *query =
            "SELECT COUNT(*) FROM INFORMATION_SCHEMA.TABLES "
            "WHERE TABLE_SCHEMA = 'bus_station'";

        if (mysql_query(conn, query) != 0) {
            throw std::runtime_error(std::string("Failed to check database: ") + mysql_error(conn));
        }

        MYSQL_RES *res = mysql_store_result(conn);
        if (res == nullptr) {
            throw std::runtime_error(
                std::string("Failed to read schema info: ") + mysql_error(conn)
            );
        }

        MYSQL_ROW row = mysql_fetch_row(res);
        const std::string count_text = (row != nullptr && row[0] != nullptr) ? row[0] : "0";
        mysql_free_result(res);

        return std::stoi(count_text) > 0;
    }

    void execute_sql_script(MYSQL *conn, const fs::path &path) {
        const std::string script = read_sql_file(path);
        if (mysql_query(conn, script.c_str()) != 0) {
            throw std::runtime_error(
                "Error executing " + path.string() + ": " + mysql_error(conn)
            );
        }

        while (true) {
            if (MYSQL_RES *res = mysql_store_result(conn); res != nullptr) {
                mysql_free_result(res);
            } else if (mysql_field_count(conn) != 0) {
                throw std::runtime_error("Error reading result in " + path.string() + ": " + mysql_error(conn));
            }

            const int status = mysql_next_result(conn);
            if (status > 0) {
                throw std::runtime_error("SQL error in " + path.string() + ": " + mysql_error(conn));
            }
            if (status == -1) {
                break;
            }
        }
    }
}

DatabaseInitializer::DatabaseInitializer(std::string db_user, std::string db_password, std::string db_host, unsigned int db_port) : user(std::move(db_user)), password(std::move(db_password)), host(std::move(db_host)), port(db_port) {}

void DatabaseInitializer::ensure_initialized() const {
    MYSQL *raw = mysql_init(nullptr);
    if (raw == nullptr) {
        throw std::runtime_error("mysql_init() failed.");
    }
    ConnectionGuard guard(raw);

    if (mysql_real_connect(guard.get(), host.c_str(), user.c_str(), password.c_str(), nullptr, port, nullptr, CLIENT_MULTI_STATEMENTS) == nullptr) {
        throw std::runtime_error(std::string("Cannot connect to MariaDB server: ") + mysql_error(guard.get()));
    }

    if (mysql_set_character_set(guard.get(), "utf8mb4") != 0) {
        throw std::runtime_error(std::string("Failed to set utf8mb4: ") + mysql_error(guard.get()));
    }

    if (database_is_initialized(guard.get())) {
        return;
    }

    const fs::path sql_dir = find_sql_directory();
    std::cout << "Database 'bus_station' not found. Initializing from " << sql_dir.string() << "...\n";

    execute_sql_script(guard.get(), sql_dir / "scheme.sql");
    execute_sql_script(guard.get(), sql_dir / "data.sql");

    std::cout << "Database initialized successfully.\n";
}