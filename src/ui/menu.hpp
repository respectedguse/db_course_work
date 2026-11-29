#ifndef UI_MENU_HPP
#define UI_MENU_HPP

#include "database.hpp"
#include "models/models.hpp"
#include "services/reports.hpp"
#include "services/route_search.hpp"

#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

class Menu {
private:
    class MenuOption {
    public:
        int key;
        std::string label;

        MenuOption(int key_value, std::string label_text) : key(key_value), label(std::move(label_text)) {}

        static MenuOption item(int key, std::string label) {
            return MenuOption(key, std::move(label));
        }

        static MenuOption group(std::string label) {
            return MenuOption(-1, std::move(label));
        }
    };

    Transport transport;
    Driver driver;
    Station station;
    Passenger passenger;
    Route route;
    Trip trip;
    Ticket ticket;
    RouteSearch route_search;
    Reports reports;
    bool colors;

    std::string color(const char *code) const;
    void notice(const std::string &message) const;
    void error(const std::string &message) const;

    void show_section(const std::string &title, const std::vector<MenuOption> &options, bool is_main_menu) const;
    void run_section(const std::string &title, const std::vector<MenuOption> &options, const std::function<void(int)> &action, bool is_main_menu = false);
    void pause() const;

    std::string ask_text(const std::string &prompt, bool allow_empty = false) const;
    int ask_int(const std::string &prompt, int minimum = 1, int maximum = std::numeric_limits<int>::max()) const;
    double ask_number(const std::string &prompt, double minimum = 0.0, double maximum = 999999.99) const;
    bool confirm(const std::string &prompt, bool default_yes = false) const;

    std::vector<RouteStop> ask_route_stops() const;

    void save_transport_form(bool is_edit);
    void save_driver_form(bool is_edit);
    void save_station_form(bool is_edit);
    void save_passenger_form(bool is_edit);
    void save_route_form(bool is_edit);
    void save_trip_form(bool is_edit);
    void create_ticket_form(bool sell_immediately);
    void edit_booking_form();

    void transport_menu();
    void driver_menu();
    void station_menu();
    void passenger_menu();
    void route_menu();
    void trip_menu();
    void ticket_menu();
    void route_search_menu();
    void reports_menu();

public:
    explicit Menu(Database &database);
    void run();
};

#endif