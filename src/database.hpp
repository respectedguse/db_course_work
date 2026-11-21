#ifndef DATABASE_HPP
#define DATABASE_HPP

#include <mysql.h>
#include <string>

class Database {
private:
    MYSQL* connection;

public:
    Database(const std::string& user, const std::string& password);

    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    MYSQL* get_connection();
};

#endif