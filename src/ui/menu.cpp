#include "menu.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

using namespace std;

namespace {
    class InputClosed {};

    string trim(const string &value) {
        size_t first = 0;
        while (first < value.size() && isspace(static_cast<unsigned char>(value[first]))) {
            ++first;
        }

        size_t last = value.size();
        while (last > first && isspace(static_cast<unsigned char>(value[last - 1]))) {
            --last;
        }
        
        return value.substr(first, last - first);
    }

    string to_upper(string value) {
        transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) { return static_cast<char>(toupper(ch)); });
        return value;
    }

    string to_lower(string value) {
        transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) { return static_cast<char>(tolower(ch)); });
        return value;
    }

    void print_seat_list(const vector<int> &seats) {
        cout << "Available seats (" << seats.size() << "):\n";
        for (size_t i = 0; i < seats.size(); ++i) {
            cout << setw(3) << seats[i] << ((i + 1) % 15 == 0 ? '\n' : ' ');
        }
        if (seats.size() % 15 != 0) {
            cout << '\n';
        }
    }
}

Menu::Menu(Database &database) : transport(database), driver(database), station(database), passenger(database), route(database), trip(database), ticket(database), route_search(database), reports(database), colors(isatty(STDOUT_FILENO) && getenv("NO_COLOR") == nullptr) {}

string Menu::color(const char *code) const {
    return colors ? string("\033[") + code + "m" : "";
}

void Menu::notice(const string &message) const {
    cout << color("1;32") << message << color("0") << '\n';
}

void Menu::error(const string &message) const {
    cerr << color("1;31") << "Error: " << message << color("0") << '\n';
}

void Menu::show_section(const string &title, const vector<MenuOption> &options, bool is_main_menu) const {
    if (colors) {
        cout << "\033[2J\033[H";
    }

    cout << color("1;36")
         << "┌────────────────────────────────────────────────────────────┐\n"
         << "│                   BUS STATION MANAGEMENT                   │\n";
    if (is_main_menu) {
        cout << "│              Database: MariaDB / bus_station               │\n";
    }
    cout << "└────────────────────────────────────────────────────────────┘\n" 
         << color("0");

    cout << color("1;33") << "  " << title << color("0") << "\n\n";

    bool first_option = true;
    for (const auto &option : options) {
        if (option.key < 0) {
            if (!first_option) {
                cout << '\n';
            }
            cout << color("90") << "  ── " << option.label << " ──" << color("0") << '\n';
        } else {
            cout << "  " << color("1;36") << setw(2) << right << option.key << color("0")
                 << "  " << option.label << '\n';
        }
        first_option = false;
    }

    cout << '\n'
         << "  " << color("1;36") << " 0" << color("0")
         << "  " << (is_main_menu ? "Exit" : "Back to Main Menu") << '\n'
         << "──────────────────────────────────────────────────────────────\n";
}

void Menu::pause() const {
    cout << color("90") << "\nPress Enter to continue..." << color("0") << flush;
    string unused;
    if (!getline(cin, unused)) {
        throw InputClosed{};
    }
}

void Menu::run_section(const string &title, const vector<MenuOption> &options, const function<void(int)> &action, bool is_main_menu) {
    while (true) {
        show_section(title, options, is_main_menu);
        const int choice = ask_int("Choose an option: ", 0, 99);
        if (choice == 0) {
            return;
        }

        const bool allowed = any_of(options.begin(), options.end(), [choice](const MenuOption &o) { return o.key == choice; });

        if (!allowed) {
            error("Unknown menu option.");
            pause();
            continue;
        }

        try {
            cout << '\n';
            action(choice);
        } catch (const exception &e) {
            error(e.what());
        }

        if (!is_main_menu) {
            pause();
        }
    }
}

string Menu::ask_text(const string &prompt, bool allow_empty) const {
    while (true) {
        cout << color("36") << prompt << color("0") << flush;
        string value;
        if (!getline(cin, value)) {
            throw InputClosed{};
        }
        value = trim(value);
        if (allow_empty || !value.empty()) {
            return value;
        }
        error("Value cannot be empty. Please try again.");
    }
}

int Menu::ask_int(const string &prompt, int minimum, int maximum) const {
    while (true) {
        const string value = ask_text(prompt);
        try {
            size_t used = 0;
            const long long number = stoll(value, &used, 10);
            if (used == value.size() && number >= minimum && number <= maximum) {
                return static_cast<int>(number);
            }
        } catch (const exception &) {
            // Invalid input.
        }
        error("Enter an integer from " + to_string(minimum) + " to " + to_string(maximum) + ".");
    }
}

double Menu::ask_number(const string &prompt, double minimum, double maximum) const {
    while (true) {
        const string value = ask_text(prompt);
        istringstream input(value);
        input.imbue(locale::classic());
        double number = 0.0;
        if (input >> number) {
            char extra;
            if (!(input >> extra) && input.eof() && isfinite(number) &&
                number >= minimum && number <= maximum) {
                return number;
            }
        }
        error("Enter a valid number (use a dot for decimals).");
    }
}

bool Menu::confirm(const string &prompt, bool default_yes) const {
    while (true) {
        const string suffix = default_yes ? " [Y/n]: " : " [y/N]: ";
        const string answer = to_lower(ask_text(prompt + suffix, true));
        if (answer.empty()) {
            return default_yes;
        }
        if (answer == "y" || answer == "yes") {
            return true;
        }
        if (answer == "n" || answer == "no") {
            return false;
        }
        error("Please answer y or n.");
    }
}

vector<RouteStop> Menu::ask_route_stops() const {
    cout << "Enter station IDs in the direction of travel.\n" << "Distance is measured from the previous station (km).\n";
    const int count = ask_int("Number of stops (2-100): ", 2, 100);

    vector<RouteStop> stops;
    stops.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i) {
        cout << "Stop " << (i + 1) << " / " << count << ":\n";
        const int id_station = ask_int("  Station ID: ");
        const double distance = (i == 0) ? 0.0 : ask_number("  Distance from previous stop (km): ", 0.01, 99999.0);
        stops.push_back({id_station, distance});
    }
    return stops;
}

void Menu::save_transport_form(bool is_edit) {
    const int id = is_edit ? ask_int("Transport ID to edit: ") : 0;
    if (is_edit) {
        transport.find_transport_by_id(id);
    }

    const string name = ask_text("Bus model: ");
    const string type = to_upper(ask_text("Type (BUS or MINIBUS): "));
    const string plate = ask_text("License plate: ");
    const int capacity = ask_int("Capacity (seats): ", 1, 100);

    if (is_edit) {
        transport.update_transport(id, name, type, plate, capacity);
    } else {
        transport.add_transport(name, type, plate, capacity);
    }
}

void Menu::save_driver_form(bool is_edit) {
    const int id = is_edit ? ask_int("Driver ID to edit: ") : 0;
    if (is_edit) {
        driver.find_driver_by_id(id);
    }

    const string surname = ask_text("Surname: ");
    const string name = ask_text("Name: ");

    if (is_edit) {
        driver.update_driver(id, surname, name);
    } else {
        driver.add_driver(surname, name);
    }
}

void Menu::save_station_form(bool is_edit) {
    const int id = is_edit ? ask_int("Station ID to edit: ") : 0;
    if (is_edit) {
        station.find_station_by_id(id);
    }

    const string name = ask_text("Station name: ");
    const string address = ask_text("Address: ");
    const string phone = ask_text("Phone (empty = none): ", true);

    if (is_edit) {
        station.update_station(id, name, address, phone);
    } else {
        station.add_station(name, address, phone);
    }
}

void Menu::save_passenger_form(bool is_edit) {
    const int id = is_edit ? ask_int("Passenger ID to edit: ") : 0;
    if (is_edit) {
        passenger.find_passenger_by_id(id);
    }

    const string surname = ask_text("Surname: ");
    const string name = ask_text("Name: ");
    const string phone = ask_text("Phone: ");

    if (is_edit) {
        passenger.update_passenger(id, surname, name, phone);
    } else {
        passenger.add_passenger(surname, name, phone);
    }
}

void Menu::save_route_form(bool is_edit) {
    const int id = is_edit ? ask_int("Route ID to edit: ") : 0;
    if (is_edit) {
        route.find_route_by_id(id);
    }

    const string number = ask_text("Route number: ");
    vector<RouteStop> stops;
    if (is_edit && confirm("Keep the current stops?", true)) {
        stops = route.get_route_stops(id);
    } else {
        stops = ask_route_stops();
    }

    if (is_edit) {
        route.update_route(id, number, stops);
    } else {
        route.add_route(number, stops);
    }
}

void Menu::save_trip_form(bool is_edit) {
    const int id = is_edit ? ask_int("Trip ID to edit: ") : 0;
    if (is_edit) {
        trip.find_trip_by_id(id);
    }

    const int route_id = ask_int("Route ID: ");
    const int transport_id = ask_int("Transport ID: ");
    const int driver_id = ask_int("Driver ID: ");
    const string departure_date = ask_text("Departure date (YYYY-MM-DD): ");
    const string departure_time = ask_text("Departure time (HH:MM): ");
    const string arrival_date = ask_text("Arrival date (YYYY-MM-DD): ");
    const string arrival_time = ask_text("Arrival time (HH:MM): ");

    if (is_edit) {
        trip.update_trip(id, route_id, transport_id, driver_id, departure_date, departure_time, arrival_date, arrival_time);
    } else {
        trip.add_trip(route_id, transport_id, driver_id, departure_date, departure_time, arrival_date, arrival_time);
    }
}

void Menu::create_ticket_form(bool sell_immediately) {
    const int trip_id = ask_int("Trip ID: ");
    const int from = ask_int("Departure station ID: ");
    const int to = ask_int("Arrival station ID: ");

    const auto free_seats = ticket.get_available_places(trip_id, from, to);
    if (free_seats.empty()) {
        error("No available seats on this segment.");
        return;
    }
    print_seat_list(free_seats);

    const int seat = ask_int("Seat number: ");
    const int passenger_id = ask_int("Passenger ID: ");
    const double price = ask_number("Ticket price (UAH): ", 0.0, 99999.99);

    const string prompt = sell_immediately ? "Confirm ticket sale?" : "Save this booking?";
    if (!confirm(prompt)) {
        notice("Action cancelled.");
        return;
    }

    if (sell_immediately) {
        ticket.buy_ticket(trip_id, passenger_id, seat, from, to, price);
    } else {
        ticket.book_ticket(trip_id, passenger_id, seat, from, to, price);
    }
}

void Menu::edit_booking_form() {
    const int ticket_id = ask_int("Booking ID to edit: ");
    ticket.find_ticket_by_id(ticket_id);

    const int passenger_id = ask_int("Passenger ID: ");
    const int from = ask_int("Departure station ID: ");
    const int to = ask_int("Arrival station ID: ");
    const int seat = ask_int("Seat number: ");
    const double price = ask_number("Ticket price (UAH): ", 0.0, 99999.99);

    if (!confirm("Save booking changes?")) {
        notice("Action cancelled.");
        return;
    }

    ticket.update_ticket(ticket_id, passenger_id, seat, from, to, price);
}

void Menu::transport_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all transport"),
        MenuOption::item(2, "Find transport by ID"),
        MenuOption::item(3, "Add transport"),
        MenuOption::item(4, "Edit transport"),
        MenuOption::item(5, "Delete transport")
    };

    run_section("TRANSPORT", options, [this](int choice) {
        switch (choice) {
            case 1:
                transport.show_all_transport();
                break;
            case 2:
                transport.find_transport_by_id(ask_int("Transport ID: "));
                break;
            case 3:
                save_transport_form(false);
                break;
            case 4:
                save_transport_form(true);
                break;
            case 5: {
                const int id = ask_int("Transport ID to delete: ");
                transport.find_transport_by_id(id);
                if (confirm("Delete this transport?")) {
                    transport.delete_transport(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::driver_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all drivers"),
        MenuOption::item(2, "Find driver by ID"),
        MenuOption::item(3, "Add driver"),
        MenuOption::item(4, "Edit driver"),
        MenuOption::item(5, "Delete driver")
    };

    run_section("DRIVERS", options, [this](int choice) {
        switch (choice) {
            case 1:
                driver.show_all_drivers();
                break;
            case 2:
                driver.find_driver_by_id(ask_int("Driver ID: "));
                break;
            case 3:
                save_driver_form(false);
                break;
            case 4:
                save_driver_form(true);
                break;
            case 5: {
                const int id = ask_int("Driver ID to delete: ");
                driver.find_driver_by_id(id);
                if (confirm("Delete this driver?")) {
                    driver.delete_driver(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::station_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all stations"),
        MenuOption::item(2, "Find station by ID"),
        MenuOption::item(3, "Add station"),
        MenuOption::item(4, "Edit station"),
        MenuOption::item(5, "Delete station")
    };

    run_section("STATIONS", options, [this](int choice) {
        switch (choice) {
            case 1:
                station.show_all_stations();
                break;
            case 2:
                station.find_station_by_id(ask_int("Station ID: "));
                break;
            case 3:
                save_station_form(false);
                break;
            case 4:
                save_station_form(true);
                break;
            case 5: {
                const int id = ask_int("Station ID to delete: ");
                station.find_station_by_id(id);
                if (confirm("Delete this station?")) {
                    station.delete_station(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::passenger_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all passengers"),
        MenuOption::item(2, "Find passenger by ID"),
        MenuOption::item(3, "Find passenger by phone"),
        MenuOption::item(4, "Add passenger"),
        MenuOption::item(5, "Edit passenger"),
        MenuOption::item(6, "Delete passenger")
    };

    run_section("PASSENGERS", options, [this](int choice) {
        switch (choice) {
            case 1:
                passenger.show_all_passengers();
                break;
            case 2:
                passenger.find_passenger_by_id(ask_int("Passenger ID: "));
                break;
            case 3:
                passenger.find_passenger_by_phone(ask_text("Phone: "));
                break;
            case 4:
                save_passenger_form(false);
                break;
            case 5:
                save_passenger_form(true);
                break;
            case 6: {
                const int id = ask_int("Passenger ID to delete: ");
                passenger.find_passenger_by_id(id);
                if (confirm("Delete this passenger?")) {
                    passenger.delete_passenger(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::route_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all routes"),
        MenuOption::item(2, "Find route by ID"),
        MenuOption::item(3, "Show route stops"),
        MenuOption::item(4, "Add route"),
        MenuOption::item(5, "Edit route"),
        MenuOption::item(6, "Delete route")
    };

    run_section("ROUTES", options, [this](int choice) {
        switch (choice) {
            case 1:
                route.show_all_routes();
                break;
            case 2:
                route.find_route_by_id(ask_int("Route ID: "));
                break;
            case 3:
                route.show_route_stops(ask_int("Route ID: "));
                break;
            case 4:
                save_route_form(false);
                break;
            case 5:
                save_route_form(true);
                break;
            case 6: {
                const int id = ask_int("Route ID to delete: ");
                route.find_route_by_id(id);
                if (confirm("Delete this route and its stops?")) {
                    route.delete_route(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::trip_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all trips"),
        MenuOption::item(2, "Find trip by ID"),
        MenuOption::item(3, "Trips by route ID"),
        MenuOption::item(4, "Trips by date"),
        MenuOption::item(5, "Add trip"),
        MenuOption::item(6, "Edit trip"),
        MenuOption::item(7, "Delete trip")
    };

    run_section("TRIPS & SCHEDULE", options, [this](int choice) {
        switch (choice) {
            case 1:
                trip.show_all_trips();
                break;
            case 2:
                trip.find_trip_by_id(ask_int("Trip ID: "));
                break;
            case 3:
                trip.show_trips_by_route(ask_int("Route ID: "));
                break;
            case 4:
                trip.show_trips_by_date(ask_text("Departure date (YYYY-MM-DD): "));
                break;
            case 5:
                save_trip_form(false);
                break;
            case 6:
                save_trip_form(true);
                break;
            case 7: {
                const int id = ask_int("Trip ID to delete: ");
                trip.find_trip_by_id(id);
                if (confirm("Delete this trip?")) {
                    trip.delete_trip(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::ticket_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "List all tickets"),
        MenuOption::item(2, "Find ticket by ID"),
        MenuOption::item(3, "Find ticket by code"),
        MenuOption::item(4, "Tickets by trip"),
        MenuOption::item(5, "Show free seats"),

        MenuOption::item(6, "Book a seat"),
        MenuOption::item(7, "Buy a ticket"),
        MenuOption::item(8, "Sell existing booking"),

        MenuOption::item(9, "Cancel booking"),
        MenuOption::item(10, "Edit booking"),
        MenuOption::item(11, "Delete cancelled ticket")
    };

    run_section("TICKETS & BOOKINGS", options, [this](int choice) {
        switch (choice) {
            case 1:
                ticket.show_all_tickets();
                break;
            case 2:
                ticket.find_ticket_by_id(ask_int("Ticket ID: "));
                break;
            case 3:
                ticket.find_ticket_by_code(ask_text("Ticket code: "));
                break;
            case 4:
                ticket.show_tickets_by_trip(ask_int("Trip ID: "));
                break;
            case 5: {
                const int trip_id = ask_int("Trip ID: ");
                const int from = ask_int("Departure station ID: ");
                const int to = ask_int("Arrival station ID: ");
                ticket.show_available_places(trip_id, from, to);
                break;
            }
            case 6:
                create_ticket_form(false);
                break;
            case 7:
                create_ticket_form(true);
                break;
            case 8: {
                const string code = ask_text("Booking code: ");
                ticket.find_ticket_by_code(code);
                if (confirm("Confirm payment and sell booking?")) {
                    ticket.sell_booked_ticket(code);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
            case 9: {
                const string code = ask_text("Booking code: ");
                ticket.find_ticket_by_code(code);
                if (confirm("Cancel this booking?")) {
                    ticket.cancel_booking(code);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
            case 10:
                edit_booking_form();
                break;
            case 11: {
                const int id = ask_int("Cancelled ticket ID: ");
                ticket.find_ticket_by_id(id);
                if (confirm("Permanently delete this cancelled ticket?")) {
                    ticket.delete_ticket(id);
                } else {
                    notice("Action cancelled.");
                }
                break;
            }
        }
    });
}

void Menu::route_search_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "Find direct routes (without a date)"),
        MenuOption::item(2, "Find scheduled trips & transfers")
    };

    run_section("ROUTE SEARCH", options, [this](int choice) {
        const int from = ask_int("Departure station ID: ");
        const int to = ask_int("Destination station ID: ");

        if (choice == 1) {
            route_search.show_direct_routes(from, to);
            return;
        }

        const string date = ask_text("Travel date (YYYY-MM-DD): ");
        string time = ask_text("Earliest departure (HH:MM, empty = 00:00): ", true);
        if (time.empty()) {
            time = "00:00";
        }
        const int transfers = ask_int("Maximum transfers (0-2): ", 0, 2);

        cout << "Note: times at intermediate stops are estimated by distance.\n" << "Verify free seats in the Tickets menu before booking.\n";
        route_search.show_routes(from, to, date, time, transfers);
    });
}

void Menu::reports_menu() {
    const vector<MenuOption> options = {
        MenuOption::item(1, "Monthly cash report"),
        MenuOption::item(2, "Route load report"),
        MenuOption::item(3, "Transport & driver load report")
    };

    run_section("REPORTS", options, [this](int choice) {
        if (choice == 1) {
            const int year = ask_int("Sale year: ", 1970, 9999);
            const int month = ask_int("Sale month (1-12): ", 1, 12);
            reports.show_cash_report(year, month);
            return;
        }

        const string from = ask_text("From date (YYYY-MM-DD): ");
        const string to = ask_text("To date (YYYY-MM-DD): ");

        if (choice == 2) {
            reports.show_route_load(from, to);
        } else {
            reports.show_bus_driver_load(from, to);
        }
    });
}

void Menu::run() {
    const vector<MenuOption> main_options = {
        MenuOption::item(1, "Transport"),
        MenuOption::item(2, "Drivers"),
        MenuOption::item(3, "Stations"),
        MenuOption::item(4, "Passengers"),

        MenuOption::item(5, "Routes"),
        MenuOption::item(6, "Trips & schedule"),
        MenuOption::item(7, "Tickets & bookings"),

        MenuOption::item(8, "Route search"),
        MenuOption::item(9, "Reports")
    };

    try {
        run_section("MAIN MENU", main_options, [this](int choice) {
            switch (choice) {
                case 1: transport_menu(); break;
                case 2: driver_menu(); break;
                case 3: station_menu(); break;
                case 4: passenger_menu(); break;
                case 5: route_menu(); break;
                case 6: trip_menu(); break;
                case 7: ticket_menu(); break;
                case 8: route_search_menu(); break;
                case 9: reports_menu(); break;
            }
        }, true);
    } catch (const InputClosed &) {
        cout << "\nInput closed. Exiting.\n";
    }

    notice("Goodbye!");
}