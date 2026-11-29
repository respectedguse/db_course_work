#ifndef PASSENGER_HPP
#define PASSENGER_HPP

#include "database.hpp"

#include <string>
#include <vector>

class Passenger {
private:
    Database &db;

public:
    explicit Passenger(Database &database);

    std::vector<std::vector<std::string>> get_all_passengers();
    std::vector<std::vector<std::string>> get_passenger_by_id(int id);
    std::vector<std::vector<std::string>> get_passenger_by_phone(const std::string &phone_number);

    void show_all_passengers();
    void find_passenger_by_id(int id);
    void find_passenger_by_phone(const std::string &phone_number);
    void add_passenger(const std::string &surname, const std::string &name, const std::string &phone_number);
    void update_passenger(int id, const std::string &surname, const std::string &name, const std::string &phone_number);
    void delete_passenger(int id);
};

#endif