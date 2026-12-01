#include "ticket.hpp"
#include "crud_utils.hpp"
#include "ui/table.hpp"

#include <iostream>
#include <set>
#include <stdexcept>

using namespace std;

namespace {
    const string TICKET_SELECT =
        "SELECT t.id, t.code_ticket, t.id_trip, CONCAT(p.surname, ' ', p.name), t.place_number, "
        "a.name, b.name, t.ticket_price, t.ticket_status, t.sale_date FROM ticket t "
        "JOIN passenger p ON p.id = t.id_passenger "
        "JOIN bus_station a ON a.id = t.id_station_dispatch "
        "JOIN bus_station b ON b.id = t.id_station_arrive ";

    const vector<string> TICKET_HEADERS = {
        "ID", "Code", "Trip", "Passenger", "Seat",
        "Departure", "Arrival", "Price", "Status", "Sale date"
    };

    class Segment {
    public:
        string route;
        int capacity;
        int start;
        int end;
    };

    void lock_trip(MYSQL *connection, const string &trip) {
        crud::require_row(crud::select(connection, "SELECT id FROM bus_trip WHERE id = " + trip + " FOR UPDATE"), "Trip not found.");
    }

    void require_future_trip(MYSQL *connection, const string &trip) {
        if (!crud::exists(connection, "SELECT id FROM bus_trip WHERE id = " + trip + " AND TIMESTAMP(date_dispatch, time_dispatch) > NOW()")) {
            throw runtime_error("Cannot modify tickets for a trip that has already departed.");
        }
    }

    Segment get_segment(MYSQL *connection, const string &trip, int from, int to) {
        string a = crud::id(from);
        string b = crud::id(to);

        auto info = crud::select(connection, "SELECT t.id_route, v.amount_places FROM bus_trip t JOIN transport v ON v.id = t.id_transport WHERE t.id = " + trip + " FOR UPDATE");
        crud::require_row(info, "Trip not found.");

        Segment segment{info[0][0], stoi(info[0][1]), 0, 0};

        auto stops = crud::select(connection, "SELECT id_station, station_order FROM route_stops WHERE id_route = " + segment.route + " AND id_station IN (" + a + ", " + b + ")");
        for (const auto &stop : stops) {
            if (stop[0] == a) {
                segment.start = stoi(stop[1]);
            }
            if (stop[0] == b) {
                segment.end = stoi(stop[1]);
            }
        }
        if (segment.start == 0 || segment.end == 0 || segment.start >= segment.end) {
            throw invalid_argument("Stations must belong to this route and be in travel order.");
        }
        return segment;
    }

    set<int> occupied_places(MYSQL *connection, const string &trip, const Segment &segment, const string &exclude = "0") {
        const string query =
            "SELECT DISTINCT t.place_number FROM ticket t "
            "JOIN route_stops a ON a.id_route = " + segment.route + " AND a.id_station = t.id_station_dispatch "
            "JOIN route_stops b ON b.id_route = " + segment.route + " AND b.id_station = t.id_station_arrive "
            "WHERE t.id_trip = " + trip + " AND t.id != " + exclude +
            " AND t.ticket_status IN ('BOOKED', 'SOLD') "
            "AND a.station_order < " + to_string(segment.end) +
            " AND b.station_order > " + to_string(segment.start);
        auto rows = crud::select(connection, query);

        set<int> occupied;
        for (const auto &row : rows) {
            occupied.insert(stoi(row[0]));
        }

        return occupied;
    }

    void validate_seat(MYSQL *connection, const string &trip, int seat, int from, int to, const string &exclude = "0") {
        auto segment = get_segment(connection, trip, from, to);
        if (seat <= 0 || seat > segment.capacity) {
            throw invalid_argument("Seat number is outside transport capacity.");
        }
        if (occupied_places(connection, trip, segment, exclude).count(seat)) {
            throw runtime_error("Seat is already booked or sold for this segment.");
        }
    }

    class PassengerInput {
    public:
        string surname;
        string name;
        string phone;
    };

    void validate_person(const PassengerInput &person) {
        crud::text(person.surname, 100, "Passenger surname");
        crud::text(person.name, 100, "Passenger name");
        crud::phone(person.phone);
    }

    string resolve_person(MYSQL *connection, const PassengerInput &person) {
        const auto rows = crud::select(connection, "SELECT id, surname, name FROM passenger WHERE phone_number = " + crud::sql_text(person.phone) + " LIMIT 1 FOR UPDATE");
        if (!rows.empty()) {
            if (rows[0][1] != person.surname || rows[0][2] != person.name) {
                throw invalid_argument("This phone number belongs to another passenger. Select the matching record or correct the name.");
            }
            return rows[0][0];
        }
        const auto inserted = crud::write(connection, "INSERT INTO passenger (surname, name, phone_number) VALUES (?, ?, ?)", {person.surname, person.name, person.phone});
        return to_string(inserted.id);
    }

    string create_ticket(MYSQL *connection, int id_trip, int passenger, int seat, int from, int to, double price, bool sold, const PassengerInput *details = nullptr) {
        string trip = crud::id(id_trip);
        string person = details ? "" : crud::id(passenger);
        if (details) validate_person(*details);
        string amount = crud::decimal(price, 999999.99, "Ticket price");

        crud::Transaction tx(connection);
        lock_trip(connection, trip);
        require_future_trip(connection, trip);
        validate_seat(connection, trip, seat, from, to);
        if (details) person = resolve_person(connection, *details);

        auto codes = crud::select(connection, "SELECT UUID()");
        string code = codes.at(0).at(0);
        const string query =
            "INSERT INTO ticket (code_ticket, id_trip, id_passenger, place_number, "
            "id_station_dispatch, id_station_arrive, ticket_price, ticket_status, sale_date) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, " + string(sold ? "CURDATE()" : "NULL") + ")";
        crud::write(connection, query, {code, trip, person, to_string(seat), to_string(from), to_string(to), amount, sold ? "SOLD" : "BOOKED"});
        tx.commit();

        cout << (sold ? "Ticket sold. Code: " : "Ticket booked. Code: ") << code << endl;
        return code;
    }

    vector<string> lock_ticket(MYSQL *connection, const string &condition) {
        auto rows = crud::select(connection, "SELECT id_trip FROM ticket WHERE " + condition);
        crud::require_row(rows, "Ticket not found.");
        lock_trip(connection, rows[0][0]);

        rows = crud::select(connection, "SELECT id, id_trip, ticket_status FROM ticket WHERE " + condition + " FOR UPDATE");
        crud::require_row(rows, "Ticket not found.");

        return rows[0];
    }
}

Ticket::Ticket(Database &database) : db(database) {}

vector<vector<string>> Ticket::get_all_tickets() {
    return crud::select(db.get_connection(), TICKET_SELECT + "ORDER BY t.id");
}

vector<vector<string>> Ticket::get_tickets_by_trip(int id_trip) {
    string id_str = crud::id(id_trip);
    return crud::select(db.get_connection(), TICKET_SELECT + "WHERE t.id_trip = " + id_str + " ORDER BY t.id");
}

vector<vector<string>> Ticket::get_ticket_by_id(int id) {
    string id_str = crud::id(id);
    return crud::select(db.get_connection(), TICKET_SELECT + "WHERE t.id = " + id_str);
}

vector<vector<string>> Ticket::get_ticket_by_code(const string &code_ticket) {
    crud::text(code_ticket, 40, "Ticket code");
    return crud::select(db.get_connection(), TICKET_SELECT + "WHERE t.code_ticket = " + crud::sql_text(code_ticket));
}

vector<vector<string>> Ticket::get_ticket_form_data(int id) {
    string id_str = crud::id(id);
    const string query =
        "SELECT id, id_trip, id_passenger, place_number, id_station_dispatch, "
        "id_station_arrive, ticket_price, ticket_status, code_ticket "
        "FROM ticket WHERE id = " + id_str;
    return crud::select(db.get_connection(), query);
}

void Ticket::show_all_tickets() {
    cout << "\nAll Ticket Records:\n";
    auto rows = get_all_tickets();
    ui::print_table(TICKET_HEADERS, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Ticket::show_tickets_by_trip(int id_trip) {
    auto rows = get_tickets_by_trip(id_trip);
    ui::print_table(TICKET_HEADERS, rows);
    cout << "\nTotal records: " << rows.size() << endl;
}

void Ticket::find_ticket_by_id(int id) {
    auto rows = get_ticket_by_id(id);

    if (rows.empty()) {
        cout << "Ticket not found." << endl;
    } else {
        ui::print_table(TICKET_HEADERS, rows);
        cout << "\nTotal records: " << rows.size() << endl;
    }
}

void Ticket::find_ticket_by_code(const string &code_ticket) {
    auto rows = get_ticket_by_code(code_ticket);

    if (rows.empty()) {
        cout << "Ticket not found." << endl;
    } else {
        ui::print_table(TICKET_HEADERS, rows);
        cout << "\nTotal records: " << rows.size() << endl;
    }
}

vector<int> Ticket::get_available_places(int id_trip, int id_station_dispatch, int id_station_arrive) {
    string trip = crud::id(id_trip);

    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);
    lock_trip(connection, trip);

    auto segment = get_segment(connection, trip, id_station_dispatch, id_station_arrive);
    auto occupied = occupied_places(connection, trip, segment);

    vector<int> available;
    for (int seat = 1; seat <= segment.capacity; ++seat) {
        if (occupied.count(seat) == 0) {
            available.push_back(seat);
        }
    }

    tx.commit();
    return available;
}

void Ticket::show_available_places(int id_trip, int id_station_dispatch, int id_station_arrive) {
    auto places = get_available_places(id_trip, id_station_dispatch, id_station_arrive);

    cout << "Available seats: " << places.size() << '\n';
    for (size_t i = 0; i < places.size(); ++i) {
        cout << places[i] << ((i + 1) % 15 == 0 ? '\n' : ' ');
    }
    cout << endl;
}

string Ticket::book_ticket(int id_trip, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    return create_ticket(db.get_connection(), id_trip, id_passenger, place_number, id_station_dispatch, id_station_arrive, ticket_price, false);
}

string Ticket::buy_ticket(int id_trip, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    return create_ticket(db.get_connection(), id_trip, id_passenger, place_number, id_station_dispatch, id_station_arrive, ticket_price, true);
}

string Ticket::book_ticket_with_passenger(int id_trip, const string &surname, const string &name, const string &phone, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    const PassengerInput details{surname, name, phone};
    return create_ticket(db.get_connection(), id_trip, 0, place_number, id_station_dispatch, id_station_arrive, ticket_price, false, &details);
}

string Ticket::buy_ticket_with_passenger(int id_trip, const string &surname, const string &name, const string &phone, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    const PassengerInput details{surname, name, phone};
    return create_ticket(db.get_connection(), id_trip, 0, place_number, id_station_dispatch, id_station_arrive, ticket_price, true, &details);
}

void Ticket::sell_booked_ticket(const string &code_ticket) {
    crud::text(code_ticket, 40, "Ticket code");

    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);

    auto row = lock_ticket(connection, "code_ticket = " + crud::sql_text(code_ticket));
    if (row[2] != "BOOKED") {
        throw runtime_error("Only an active booking can be sold.");
    }

    require_future_trip(connection, row[1]);
    crud::write(connection, "UPDATE ticket SET ticket_status = 'SOLD', sale_date = CURDATE() WHERE id = ?", {row[0]});
    tx.commit();
    cout << "Booking sold successfully." << endl;
}

void Ticket::cancel_booking(const string &code_ticket) {
    crud::text(code_ticket, 40, "Ticket code");
    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);

    auto row = lock_ticket(connection, "code_ticket = " + crud::sql_text(code_ticket));
    if (row[2] != "BOOKED") {
        throw runtime_error("Only an active booking can be cancelled.");
    }

    crud::write(connection, "UPDATE ticket SET ticket_status = 'CANCELLED', sale_date = NULL WHERE id = ?", {row[0]});
    tx.commit();
    cout << "Booking cancelled successfully." << endl;
}

namespace {
    void update_ticket_impl(MYSQL *connection, int id, int passenger_id, const PassengerInput *details, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
        string id_str = crud::id(id);
        string passenger_key = details ? "" : crud::id(passenger_id);
        if (details) validate_person(*details);
        string price = crud::decimal(ticket_price, 999999.99, "Ticket price");

        crud::Transaction tx(connection);
        const auto row = lock_ticket(connection, "id = " + id_str);
        if (row[2] != "BOOKED") {
            throw runtime_error("Only an active booking can be updated.");
        }
        require_future_trip(connection, row[1]);
        validate_seat(connection, row[1], place_number, id_station_dispatch, id_station_arrive, id_str);
        if (details) passenger_key = resolve_person(connection, *details);

        crud::write(connection, "UPDATE ticket SET id_passenger = ?, place_number = ?, id_station_dispatch = ?, id_station_arrive = ?, ticket_price = ? WHERE id = ?", {passenger_key, to_string(place_number), to_string(id_station_dispatch), to_string(id_station_arrive), price, id_str});
        tx.commit();
        cout << "Booking updated successfully." << endl;
    }
}

void Ticket::update_ticket(int id, int id_passenger, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    update_ticket_impl(db.get_connection(), id, id_passenger, nullptr, place_number, id_station_dispatch, id_station_arrive, ticket_price);
}

void Ticket::update_ticket_with_passenger(int id, const string &surname, const string &name, const string &phone, int place_number, int id_station_dispatch, int id_station_arrive, double ticket_price) {
    const PassengerInput details{surname, name, phone};
    update_ticket_impl(db.get_connection(), id, 0, &details, place_number, id_station_dispatch, id_station_arrive, ticket_price);
}

void Ticket::delete_ticket(int id) {
    string id_str = crud::id(id);

    MYSQL *connection = db.get_connection();
    crud::Transaction tx(connection);

    auto row = lock_ticket(connection, "id = " + id_str);
    if (row[2] != "CANCELLED") {
        throw runtime_error("Only a cancelled booking can be deleted.");
    }

    crud::write(connection, "DELETE FROM ticket WHERE id = ?", {row[0]});
    tx.commit();
    cout << "Cancelled ticket deleted successfully." << endl;
}