#include "src/database.hpp"
#include "src/db_initializer.hpp"
#include "src/ui/menu.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
    std::string env_or(const char *key, const std::string &fallback) {
        const char *value = std::getenv(key);
        return (value != nullptr && value[0] != '\0') ? value : fallback;
    }
}

int main() {
    try {
        const std::string db_user = env_or("BUS_DB_USER", "root");
        const std::string db_password = env_or("BUS_DB_PASSWORD", "root");

        DatabaseInitializer initializer(db_user, db_password);
        initializer.ensure_initialized();

        Database database(db_user, db_password);
        Menu menu(database);
        menu.run();
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}