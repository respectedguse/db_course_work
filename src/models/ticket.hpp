#ifndef TICKET_HPP
#define TICKET_HPP

#include "database.hpp"

#include <string>
#include <vector>

class Ticket {
private:
    Database &db;

public:
    explicit Ticket(Database &database);

    std::vector<std::vector<std::string>> get_all_tickets();
    std::vector<std::vector<std::string>> get_tickets_by_trip(int id_trip);
    std::vector<std::vector<std::string>> get_ticket_by_id(int id);
    std::vector<std::vector<std::string>> get_ticket_by_code(const std::string &code_ticket);
    std::vector<std::vector<std::string>> get_ticket_form_data(int id);

    void show_all_tickets();
    void show_tickets_by_trip(int id);
    void show_available_places(int id_trip, int id_station_dispatch, int id_station_arrive);

    void find_ticket_by_id(int id);
    void find_ticket_by_code(const std::string &code_ticket);

    std::vector<int> get_available_places(int id_trip, int id_station_dispatch, int id_station_arrive);

    std::string book_ticket(int id_trip, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price);
    std::string buy_ticket(int id_trip, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price);

    void sell_booked_ticket(const std::string &code_ticket);
    void cancel_booking(const std::string &code_ticket);

    void update_ticket(int id, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price);
    void delete_ticket(int id);
};

#endif