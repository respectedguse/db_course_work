#ifndef CRUD_UTILS_HPP
#define CRUD_UTILS_HPP

#include "database.hpp"
#include "ui/table.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace crud {
    using std::string;
    using std::vector;
    using Rows = vector<vector<string>>;
    using Result = std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>;
    using Statement = std::unique_ptr<MYSQL_STMT, decltype(&mysql_stmt_close)>;

    inline void execute(MYSQL *connection, const string &sql) {
        if (mysql_query(connection, sql.c_str()) != 0) {
            throw std::runtime_error(mysql_error(connection));
        }
    }

    inline Rows select(MYSQL *connection, const string &sql) {
        execute(connection, sql);
        Result result(mysql_store_result(connection), mysql_free_result);
        if (!result) {
            throw std::runtime_error(mysql_error(connection));
        }

        Rows rows;
        MYSQL_ROW row;
        while((row = mysql_fetch_row(result.get())) != nullptr) {
            vector<string> values;
            for (unsigned int i = 0; i < mysql_num_fields(result.get()); ++i) {
                values.emplace_back(row[i] ? row[i] : "NULL");
            }
            rows.push_back(values);
        }

        return rows;
    }

    class Change {
    public:
        my_ulonglong affected;
        my_ulonglong id;
    };

    inline Change write(MYSQL *connection, const string &sql, const vector<string> &values) {
        Statement stmt(mysql_stmt_init(connection), mysql_stmt_close);
        if (!stmt) {
            throw std::runtime_error(mysql_error(connection));
        } 
        if (mysql_stmt_prepare(stmt.get(), sql.c_str(), sql.size()) != 0) {
            throw std::runtime_error(mysql_stmt_error(stmt.get()));
        }
        if (mysql_stmt_param_count(stmt.get()) != values.size()) {
            throw std::logic_error("Incorrect SQL parameter count.");
        } 

        vector<MYSQL_BIND> params(values.size(), MYSQL_BIND{});
        vector<unsigned long> lengths(values.size());

        for (size_t i = 0; i < values.size(); ++i) {
            lengths[i] = values[i].size();
            params[i].buffer_type = MYSQL_TYPE_STRING;
            params[i].buffer = const_cast<char *>(values[i].c_str());
            params[i].buffer_length = lengths[i];
            params[i].length = &lengths[i];
        }

        if ((!params.empty() && mysql_stmt_bind_param(stmt.get(), params.data()) != 0) || mysql_stmt_execute(stmt.get()) != 0) {
            throw std::runtime_error(mysql_stmt_error(stmt.get()));
        }

        return {
            mysql_stmt_affected_rows(stmt.get()),
            mysql_stmt_insert_id(stmt.get())
        };
    }

    class Transaction {
    private:
        MYSQL *connection;
        bool committed = false;
    
    public:
        explicit Transaction(MYSQL *conn) : connection(conn) {
            execute(connection, "SET TRANSACTION ISOLATION LEVEL READ COMMITTED");
            execute(connection, "START TRANSACTION");
        }
        Transaction(const Transaction &) = delete;
        Transaction &operator=(const Transaction &) = delete;

        void commit() {
            execute(connection, "COMMIT");
            committed = true;
        }

        ~Transaction() {
            if (!committed) {
                mysql_rollback(connection);
            }
        }
    };

    inline string id(int value) {
        if (value <= 0) {
            throw std::invalid_argument("ID must be a positive integer.");
        }
        return std::to_string(value);
    }

    inline void text(const string &value, size_t max_length, const string &label) {
        auto is_control_char = [](unsigned char ch) {
            return ch < 32 || ch == 127;
        };

        if (value.find_first_not_of(" \t\r\n") == string::npos || ui::text_width(value) > max_length || std::any_of(value.begin(), value.end(), is_control_char)) {
            throw std::invalid_argument(label + " must contain 1-" + std::to_string(max_length) + " characters on one line.");
        }
    }

    inline void phone(const string &value) {
        text(value, 20, "Phone number");
        if (value.find_first_not_of("0123456789+()- ") != string::npos || value.find_first_of("0123456789") == string::npos) {
            throw std::invalid_argument("Invalid phone number.");
        }
    }

    inline void require_row(const Rows &rows, const string &message) {
        if (rows.empty()) {
            throw std::runtime_error(message);
        }
    }

    inline bool exists(MYSQL *connection, const string &sql) {
        return !select(connection, sql).empty();
    }

    inline string sql_text(const string &value) {
        const char *digits = "0123456789ABCDEF";
        string out = "CONVERT(X'";
        for (unsigned char ch : value) {
            out += digits[ch >> 4];
            out += digits[ch & 15];
        }
        return out + "' USING utf8mb4)";
    }

    inline string decimal(double value, double maximum, const string &label) {
        if (!std::isfinite(value) || value < 0 || value > maximum || std::abs(value * 100 - std::round(value * 100)) > 0.00001) {
            throw std::invalid_argument(label + " must be in range, with at most two decimal places.");

        }

        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(2) << value;
        return out.str();
    }
} 

#endif