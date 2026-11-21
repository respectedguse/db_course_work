#ifndef DRIVER_HPP
#define DRIVER_HPP

#include "database.hpp"
#include <string>

class Driver {
private:
    Database &db;

    void print_drivers(MYSQL_RES *result);
    void validate_driver(const std::string &surname, const std::string &name);

public:
    Driver(Database &database);

    void show_all_drivers();
    void find_driver_by_id(int id);
    void add_driver(const std::string &surname, const std::string &name);
    void update_driver(int id, const std::string &surname, const std::string &name);
    void delete_driver(int id);
};

#endif
