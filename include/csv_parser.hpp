#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <functional>

namespace gtfs {

class CsvParser {
public:
    // View into a single CSV row. Fields are views into the file buffer.
    class Row {
    public:
        // Returns view to field value, or empty if column not found.
        std::string_view operator[](std::string_view col_name) const;
        std::size_t size() const;

    private:
        friend class CsvParser;
        const std::unordered_map<std::string, std::size_t>* header_index_;
        std::vector<std::string_view>                       fields_;
    };

    // Loads entire file into memory; throws on failure.
    explicit CsvParser(const std::string& filepath);

    CsvParser(const CsvParser&) = delete;
    CsvParser& operator=(const CsvParser&) = delete;

    // Iterates data rows; callback returning false stops parsing.
    void parse(std::function<bool(const Row&)> callback);

    const std::vector<std::string>& columns() const;
    std::size_t rows_processed() const;

private:
    std::string                               buffer_;
    std::vector<std::string>                  columns_;
    std::unordered_map<std::string, std::size_t> header_index_;
    std::size_t                               rows_processed_ = 0;

    // Splits a line into tokens using string_view to avoid copies.
    void tokenize_line(std::string_view line, std::vector<std::string_view>& out);
};

// Converts "HH:MM:SS" (even post-midnight) to seconds from midnight.
int32_t parse_time_to_seconds(std::string_view hh_mm_ss);

} // namespace gtfs