#ifndef TRANSPORT_HPP
#define TRANSPORT_HPP

#include "src/database.hpp"

#include <string>
#include <vector>

class Transport {
private:
    Database &db;

    void validate_transport(const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity);

public:
    explicit Transport(Database &database);

    std::vector<std::vector<std::string>> get_all_transport();
    std::vector<std::vector<std::string>> get_transport_by_id(int id);

    void show_all_transport();
    void find_transport_by_id(int id);
    void add_transport(const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity);
    void update_transport(int id, const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity);
    void delete_transport(int id);
};

#endif