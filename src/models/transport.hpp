#ifndef TRANSPORT_HPP
#define TRANSPORT_HPP

#include "src/database.hpp"

class Transport {
private:
    Database &db;

    void print_transport(MYSQL_RES *result);
    void validate_transport(const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity);

public:
    Transport(Database &database);

    void show_all_transport();
    void find_transport_by_id(int id);
    void add_transport(const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity);
    void update_transport(const std::string &bus_name, const std::string &type, const std::string &license_plate, int capacity, int id);
    void delete_transport(int id);
};

#endif