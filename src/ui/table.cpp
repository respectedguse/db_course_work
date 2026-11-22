#include "table.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>    
#include <utility>

using namespace std;

namespace ui {
    size_t text_width(const string &text) {
        size_t width = 0;
        for (unsigned char ch: text) {
            if ((ch & 0xC0) != 0x80) {
                ++width;
            }
        }
        return width;
    }

    void print_table(const vector<string> &headers, const vector<vector<string>> &rows) {
        if (headers.empty()) {
            return;
        }
    
        const size_t cols = headers.size();
        vector<size_t> widths(cols, 0);

        for (size_t i = 0; i < cols; ++i) {
            widths[i] = text_width(headers[i]);
        }

        for (const auto &row : rows) {
            for (size_t i = 0; i < cols && i < row.size(); ++i) {
                widths[i] = max(widths[i], text_width(row[i]));
            }
        }

        auto print_line = [&]() {
            cout << '+';
            for (size_t width : widths) {
                cout << string(width + 2, '-') << '+';
            }
            cout << '\n';
        };

        auto print_row = [&](const vector<string> &values) {
            print_line();
            cout << '|';
            for (size_t i = 0; i < cols; ++i) {
                const string cell = (i < values.size()) ? values[i] : "";
                const size_t pad = widths[i] - text_width(cell);
                cout << ' ' << cell << string(pad, ' ') << " |";
            }
            cout << '\n';
        };

        print_row(headers);
        for (const auto &values : rows) {
            print_row(values);
        }
        print_line();
    }

    void print_mysql_table(MYSQL_RES *result, const vector<string> &headers, const string &null_text) {
        if (result == nullptr) {
            throw invalid_argument("MYSQL_RES pointer is null.");
        }

        const unsigned int num_fields = mysql_num_fields(result);
        if (num_fields < headers.size()) {
            throw runtime_error("Query returned fewer columns than table headers.");
        }

        vector<vector<string>> rows;
        rows.reserve(mysql_num_rows(result));

        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result)) != nullptr) {
            vector<string> values;
            values.reserve(headers.size());
            for (size_t i = 0; i < headers.size(); ++i) {
                values.push_back(row[i] ? row[i] : null_text);
            }
            rows.push_back(move(values));
        }

        print_table(headers, rows);
    }
}
