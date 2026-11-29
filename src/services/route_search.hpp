#ifndef ROUTE_SEARCH_HPP
#define ROUTE_SEARCH_HPP

#include "database.hpp"

#include <string>
#include <vector>

class SearchLeg {
public:
    int trip_id;
    std::string route_number;
    int from_station;
    int to_station;
    std::string from_name;
    std::string to_name;
    std::string departure;
    std::string arrival;
    long long departure_minute;
    long long arrival_minute;
};

class SearchOption {
public:
    std::vector<SearchLeg> legs;
    int transfers;
    int duration_minutes;
};

class RouteSearch {
private:
    Database &db;
public:
    explicit RouteSearch(Database &database);

    std::vector<std::vector<std::string>> get_direct_routes(int from_station, int to_station);

    void show_direct_routes(int from_station, int to_station);
    void show_routes(int from_station, int to_station, const std::string &date, const std::string &earliest_time = "00:00", int max_transfers = 2);

    std::vector<SearchOption> find_routes(int from_station, int to_station, const std::string &date, const std::string &earliest_time = "00:00", int max_transfers = 2);
};

#endif
