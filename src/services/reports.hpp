#ifndef REPORTS_HPP
#define REPORTS_HPP

#include "database.hpp"

#include <string>
#include <vector>

class CashReport {
public:
    std::string period;
    std::vector<std::vector<std::string>> rows;
    long long tickets = 0;
    std::string total_uah;
};

class RouteLoadReport {
public:
    std::vector<std::vector<std::string>> rows;
};

class BusDriverLoadReport {
public:
    std::vector<std::vector<std::string>> buses;
    std::vector<std::vector<std::string>> drivers;
};

class Reports {
private:
    Database &db;

public:
    explicit Reports(Database &database);

    CashReport get_cash_report(int year, int month);
    RouteLoadReport get_route_load(const std::string &date_from, const std::string &date_to);
    BusDriverLoadReport get_bus_driver_load(const std::string &date_from, const std::string &date_to);

    void show_cash_report(int year, int month);
    void show_route_load(const std::string &date_from, const std::string &date_to);
    void show_bus_driver_load(const std::string &date_from, const std::string &date_to);
};

#endif