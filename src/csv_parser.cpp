#include "csv_parser.hpp"
#include <fstream>
#include <stdexcept>

namespace gtfs {

// Reads the entire file into a single heap-allocated buffer. 
// One allocation per file is the foundation of our zero-copy strategy.
CsvParser::CsvParser(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);
    if (!file.is_open())
        throw std::runtime_error("CsvParser: cannot open file: " + filepath);

    const std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    buffer_.resize(static_cast<std::size_t>(size));
    if (!file.read(buffer_.data(), size))
        throw std::runtime_error("CsvParser: failed to read file: " + filepath);
}

// Tokenizes a line into string_views.
// Handles RFC 4180 quotes: double quotes ("") are unescaped in-place within our buffer.
void CsvParser::tokenize_line(std::string_view line, std::vector<std::string_view>& out) {
    out.clear();
    const char* p = line.data();
    const char* end = line.data() + line.size();

    while (p <= end) {
        if (p == end) {
            out.push_back({});
            break;
        }

        if (*p == '"') {
            ++p; // Skip opening quote
            char* write = const_cast<char*>(p);
            const char* field_start = write;

            while (p < end) {
                if (*p == '"') {
                    if (p + 1 < end && *(p + 1) == '"') {
                        *write++ = '"'; // Unescape "" to "
                        p += 2;
                    } else {
                        ++p; // Skip closing quote
                        break;
                    }
                } else {
                    *write++ = *p++;
                }
            }
            out.push_back(std::string_view(field_start, static_cast<std::size_t>(write - field_start)));
            if (p < end && *p == ',') ++p;
        } else {
            const char* field_start = p;
            while (p < end && *p != ',') ++p;
            out.push_back(std::string_view(field_start, static_cast<std::size_t>(p - field_start)));
            if (p < end) ++p;
        }
    }
}

// Parses the file line-by-line. The callback pattern prevents storing the whole table in RAM.
void CsvParser::parse(std::function<bool(const Row&)> callback) {
    rows_processed_ = 0;
    columns_.clear();
    header_index_.clear();

    std::string_view buf(buffer_);
    std::size_t pos = 0;

    auto next_line = [&]() -> std::string_view {
        if (pos >= buf.size()) return {};
        std::size_t start = pos;
        while (pos < buf.size() && buf[pos] != '\n') ++pos;
        std::string_view line = buf.substr(start, pos - start);
        if (pos < buf.size()) ++pos;
        if (!line.empty() && line.back() == '\r')
            line = line.substr(0, line.size() - 1); // Handle CRLF
        return line;
    };

    // Parse header to build the column-to-index map.
    std::string_view header_line = next_line();
    if (header_line.empty()) return;

    std::vector<std::string_view> tmp;
    tmp.reserve(16);
    tokenize_line(header_line, tmp);

    columns_.reserve(tmp.size());
    for (std::size_t i = 0; i < tmp.size(); ++i) {
        std::string_view col = tmp[i];
        // Remove UTF-8 BOM if present
        if (i == 0 && col.size() >= 3 &&
            static_cast<unsigned char>(col[0]) == 0xEF &&
            static_cast<unsigned char>(col[1]) == 0xBB &&
            static_cast<unsigned char>(col[2]) == 0xBF) {
            col = col.substr(3);
        }
        columns_.emplace_back(col);
        header_index_[columns_.back()] = i;
    }

    Row row;
    row.header_index_ = &header_index_;
    row.fields_.reserve(columns_.size());

    // Iterate data rows
    while (true) {
        std::string_view line = next_line();
        if (line.empty() && pos >= buf.size()) break;
        if (line.empty()) continue;

        tokenize_line(line, row.fields_);
        ++rows_processed_;
        if (!callback(row)) break;
    }
}

const std::vector<std::string>& CsvParser::columns() const { return columns_; }
std::size_t CsvParser::rows_processed() const { return rows_processed_; }

// O(1) field lookup using the precomputed header map.
std::string_view CsvParser::Row::operator[](std::string_view col_name) const {
    auto it = header_index_->find(std::string(col_name));
    if (it == header_index_->end()) return {};
    const std::size_t idx = it->second;
    if (idx >= fields_.size()) return {};
    return fields_[idx];
}

std::size_t CsvParser::Row::size() const { return fields_.size(); }

// Converts HH:MM:SS to seconds. Handles values > 24:00:00 (GTFS post-midnight).
int32_t parse_time_to_seconds(std::string_view s) {
    if (s.size() < 7) return -1;

    const auto c1 = s.find(':');
    const auto c2 = s.find(':', c1 + 1);
    if (c1 == std::string_view::npos || c2 == std::string_view::npos) return -1;

    auto to_int = [](std::string_view tok) -> int32_t {
        if (tok.empty()) return -1;
        int32_t v = 0;
        for (char c : tok) {
            if (c < '0' || c > '9') return -1;
            v = v * 10 + (c - '0');
        }
        return v;
    };

    const int32_t hh = to_int(s.substr(0, c1));
    const int32_t mm = to_int(s.substr(c1 + 1, c2 - c1 - 1));
    const int32_t ss = to_int(s.substr(c2 + 1));

    if (hh < 0 || mm < 0 || mm > 59 || ss < 0 || ss > 59) return -1;
    return hh * 3600 + mm * 60 + ss;
}

} // namespace gtfs