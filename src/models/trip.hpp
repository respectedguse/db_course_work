#ifndef TRIP_HPP
#define TRIP_HPP

#include "database.hpp"

#include <string>

class Trip {
private:
    Database &db;
public:
    explicit Trip(Database &database);

    void show_all_trips();
    void show_trips_by_route(int route_id);
    void show_trips_by_date(const std::string &date);

    void find_trip_by_id(int id);

    void add_trip(int id_route, int id_transport, int id_driver, const std::string &date_dispatch, const std::string &time_dispatch, const std::string &date_arrive, const std::string &time_arrive);
    void update_trip(int id, int id_route, int id_transport, int id_driver, const std::string &date_dispatch, const std::string &time_dispatch, const std::string &date_arrive, const std::string &time_arrive);
    void delete_trip(int id);
};

#endif