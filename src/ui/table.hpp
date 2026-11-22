#ifndef UI_TABLE_HPP
#define UI_TABLE_HPP

#include <mysql.h>
#include <cstddef>
#include <string>
#include <vector>

namespace ui {
    std::size_t text_width(const std::string &text);
    
    void print_table(const std::vector<std::string> &headers, const std::vector<std::vector<std::string>> &rows);
    void print_mysql_table(MYSQL_RES *result, const std::vector<std::string> &headers, const std::string &null_text = "NULL");
}

#endif