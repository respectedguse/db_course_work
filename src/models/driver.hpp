#ifndef DRIVER_HPP
#define DRIVER_HPP

#include "src/database.hpp"

#include <string>
#include <vector>

class Driver {
private:
    Database &db;

    void validate_driver(const std::string &surname, const std::string &name);

public:
    explicit Driver(Database &database);

    std::vector<std::vector<std::string>> get_all_drivers();
    std::vector<std::vector<std::string>> get_driver_by_id(int id);

    void show_all_drivers();
    void find_driver_by_id(int id);
    void add_driver(const std::string &surname, const std::string &name);
    void update_driver(int id, const std::string &surname, const std::string &name);
    void delete_driver(int id);
};

#endif
