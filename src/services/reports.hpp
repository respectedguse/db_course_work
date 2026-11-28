#ifndef REPORTS_HPP
#define REPORTS_HPP

#include "database.hpp"

#include <string>

class Reports {
private:
    Database &db;

public:
    explicit Reports(Database &database);

    void show_cash_report(int year, int month);
    void show_route_load(const std::string &date_from, const std::string &date_to);
    void show_bus_driver_load(const std::string &date_from, const std::string &date_to);
};

#endif
