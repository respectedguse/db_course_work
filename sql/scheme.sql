CREATE DATABASE IF NOT EXISTS bus_station 
CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci;

USE bus_station;

CREATE TABLE IF NOT EXISTS transport (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    bus_name VARCHAR(100) NOT NULL,
    type ENUM('BUS', 'MINIBUS') NOT NULL,
    license_plate VARCHAR(20) NOT NULL UNIQUE,
    amount_places SMALLINT UNSIGNED NOT NULL,
    CONSTRAINT chk_transport_places CHECK (amount_places > 0)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS driver (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    surname VARCHAR(100) NOT NULL,
    name VARCHAR(100) NOT NULL
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS bus_station (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(150) NOT NULL,
    address VARCHAR(255) NOT NULL,
    phone_number VARCHAR(20) NULL UNIQUE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS route (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    number_route VARCHAR(20) NOT NULL UNIQUE,
    id_begin_station INT UNSIGNED NOT NULL,
    id_end_station INT UNSIGNED NOT NULL,
    CONSTRAINT fk_route_begin FOREIGN KEY (id_begin_station)
        REFERENCES bus_station(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_route_end FOREIGN KEY (id_end_station)
        REFERENCES bus_station(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT chk_route_stations CHECK (id_begin_station <> id_end_station)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS route_stops (
    id_route INT UNSIGNED NOT NULL,
    id_station INT UNSIGNED NOT NULL,
    station_order SMALLINT UNSIGNED NOT NULL,
    dist_prev_station DECIMAL(8,2) NOT NULL,
    PRIMARY KEY (id_route, id_station),
    UNIQUE KEY uq_route_station_order (id_route, station_order),
    CONSTRAINT fk_route_stops_route FOREIGN KEY (id_route)
        REFERENCES route(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_route_stops_station FOREIGN KEY (id_station)
        REFERENCES bus_station(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT chk_route_stops_order CHECK (station_order >= 1),
    CONSTRAINT chk_route_stops_dist CHECK (
        (station_order = 1 AND dist_prev_station = 0)
        OR
        (station_order > 1 AND dist_prev_station > 0)
    )
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS bus_trip (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    id_route INT UNSIGNED NOT NULL,
    id_transport INT UNSIGNED NOT NULL,
    id_driver INT UNSIGNED NOT NULL,
    date_dispatch DATE NOT NULL,
    time_dispatch TIME NOT NULL,
    date_arrive DATE NOT NULL,
    time_arrive TIME NOT NULL,
    CONSTRAINT fk_bus_trip_route FOREIGN KEY (id_route)
        REFERENCES route(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_bus_trip_transport FOREIGN KEY (id_transport)
        REFERENCES transport(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_bus_trip_driver FOREIGN KEY (id_driver)
        REFERENCES driver(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT chk_bus_trip_datetime CHECK (
        date_arrive > date_dispatch
        OR
        (date_arrive = date_dispatch AND time_arrive > time_dispatch)
    )
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS passenger (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    surname VARCHAR(100) NOT NULL,
    name VARCHAR(100) NOT NULL,
    phone_number VARCHAR(20) NOT NULL UNIQUE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS ticket (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    code_ticket VARCHAR(40) NOT NULL UNIQUE,
    id_trip INT UNSIGNED NOT NULL,
    id_passenger INT UNSIGNED NOT NULL,
    place_number SMALLINT UNSIGNED NOT NULL,
    id_station_dispatch INT UNSIGNED NOT NULL,
    id_station_arrive INT UNSIGNED NOT NULL,
    ticket_price DECIMAL(10,2) NOT NULL,
    ticket_status ENUM('BOOKED', 'SOLD', 'CANCELLED') NOT NULL DEFAULT 'BOOKED',
    sale_date DATE NULL DEFAULT NULL,
    CONSTRAINT fk_ticket_trip FOREIGN KEY (id_trip)
        REFERENCES bus_trip(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_ticket_passenger FOREIGN KEY (id_passenger)
        REFERENCES passenger(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_ticket_station_dispatch FOREIGN KEY (id_station_dispatch)
        REFERENCES bus_station(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT fk_ticket_station_arrive FOREIGN KEY (id_station_arrive)
        REFERENCES bus_station(id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    CONSTRAINT chk_ticket_place CHECK (place_number > 0),
    CONSTRAINT chk_ticket_stations CHECK (id_station_dispatch <> id_station_arrive),
    CONSTRAINT chk_ticket_price CHECK (ticket_price >= 0),
    CONSTRAINT chk_ticket_sale_date CHECK (
        (ticket_status = 'SOLD' AND sale_date IS NOT NULL)
        OR
        (ticket_status IN ('BOOKED', 'CANCELLED') AND sale_date IS NULL)
    )
) ENGINE=InnoDB;