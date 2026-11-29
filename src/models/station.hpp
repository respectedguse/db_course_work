#ifndef STATION_HPP
#define STATION_HPP

#include "src/database.hpp"

#include <string>
#include <vector>

class Station {
private:
    Database &db;

    void validate_station(const std::string &name, const std::string &address, const std::string &phone_number);

public:
    explicit Station(Database &database);

    std::vector<std::vector<std::string>> get_all_stations();
    std::vector<std::vector<std::string>> get_station_by_id(int id);

    void show_all_stations();
    void find_station_by_id(int id);
    void add_station(const std::string &name, const std::string &address, const std::string &phone_number = "");
    void update_station(int id, const std::string &name, const std::string &address, const std::string &phone_number = "");
    void delete_station(int id);
};

#endif
