#ifndef STATION_HPP
#define STATION_HPP

#include "database.hpp"
#include <string>

class Station {
private:
    Database &db;

    void print_stations(MYSQL_RES *result);
    void validate_station(const std::string &name, const std::string &address, const std::string &phone_number);

public:
    Station(Database &database);

    void show_all_stations();
    void find_station_by_id(int id);
    void add_station(const std::string &name, const std::string &address, const std::string &phone_number = "");
    void update_station(int id, const std::string &name, const std::string &address, const std::string &phone_number = "");
    void delete_station(int id);
};

#endif
