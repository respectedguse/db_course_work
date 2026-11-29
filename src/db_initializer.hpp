#ifndef DB_INITIALIZER_HPP
#define DB_INITIALIZER_HPP

#include <string>

class DatabaseInitializer {
private:
    std::string user;
    std::string password;
    std::string host;
    unsigned int port;

public:
    DatabaseInitializer(std::string db_user, std::string db_password, std::string db_host = "localhost", unsigned int db_port = 0);

    void ensure_initialized() const;
};

#endif