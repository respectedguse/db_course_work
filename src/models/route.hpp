#ifndef ROUTE_HPP
#define ROUTE_HPP

#include "database.hpp"

#include <string>
#include <vector>

class RouteStop{
public:
    int id_station;
    double dist_prev_station;
};

class Route {
private:
    Database &db;
public:
    explicit Route(Database &database);

    std::vector<std::vector<std::string>> get_all_routes();
    std::vector<std::vector<std::string>> get_route_by_id(int id);
    std::vector<std::vector<std::string>> get_route_stops_table(int id);
    std::vector<RouteStop> get_route_stops(int id);

    void show_all_routes();
    void find_route_by_id(int id);
    void show_route_stops(int id);
    void add_route(const std::string &number_route, const std::vector<RouteStop> &stops);
    void update_route(int id, const std::string &number_route, const std::vector<RouteStop> &stops);
    void delete_route(int id);
};

#endif
