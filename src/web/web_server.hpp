#ifndef WEB_SERVER_HPP
#define WEB_SERVER_HPP

#include "database.hpp"
#include "httplib.h"
#include "models/models.hpp"
#include "services/reports.hpp"
#include "services/route_search.hpp"

#include <mutex>
#include <string>

class WebServer {
private:
    std::mutex db_mutex;
    httplib::Server http;
    Transport transport;
    Driver driver;
    Station station;
    Passenger passenger;
    Route route;
    Trip trip;
    Ticket ticket;
    RouteSearch route_search;
    Reports reports;

    void register_routes();

public:
    explicit WebServer(Database &database);
    bool run(const std::string &host, int port);
    void stop();
};

#endif