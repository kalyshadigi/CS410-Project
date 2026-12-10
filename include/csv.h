#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace csv {

using Row  = std::vector<std::string>;
using Rows = std::vector<Row>;

inline std::string escape(const std::string& s) {
    if (s.find_first_of(",\"\r\n") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";   // double the quotes
        else out += c;
    }
    return out + "\"";
}

inline std::string joinRow(const Row& fields) {
    std::string line;
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i) line += ',';
        line += escape(fields[i]);
    }
    return line;
}

/**
 * CSV parser adapted from:
 * https://mojoauth.com/dev-guides/serialize-and-deserialize-csv-with-cpp
 *
 * Original source accessed December 2026.
 * May be modified for use in the CS410 Library project.
 */
inline Rows parse(const std::string& in) {
    Rows rows;
    Row row;
    std::string field;
    bool inq = false;
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (inq) {
            if (c == '"' && i + 1 < in.size() && in[i + 1] == '"') { field += '"'; ++i; }
            else if (c == '"') inq = false;
            else field += c;
        } else if (c == '"') inq = true;
        else if (c == ',') { row.push_back(field); field.clear(); }
        else if (c == '\n') { row.push_back(field); field.clear(); rows.push_back(row); row.clear(); }
        else if (c != '\r') field += c;
    }
    if (!field.empty() || !row.empty()) { row.push_back(field); rows.push_back(row); }
    return rows;
}

// Returns false if the file can't be opened. Header row is dropped by default.
inline bool readFile(const std::string& path, Rows& out, bool skipHeader = true) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    std::stringstream buf;
    buf << file.rdbuf();
    std::string text = buf.str();

    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);   // UTF-8 BOM (Excel adds this)

    out = parse(text);
    if (skipHeader && !out.empty()) out.erase(out.begin());

    // drop blank lines (parse() yields a single empty field for them)
    out.erase(std::remove_if(out.begin(), out.end(),
                  [](const Row& r) { return r.size() == 1 && r[0].empty(); }),
              out.end());
    return true;
}

inline void writeFile(const std::string& path, const std::string& header, const Rows& rows) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write " + tmp);
        out << header << '\n';
        for (const auto& r : rows) out << joinRow(r) << '\n';
        out.flush();
        if (!out) throw std::runtime_error("Write failed for " + tmp);
    }
    std::filesystem::rename(tmp, path);   // replaces an existing file; no remove() gap
}

} // namespace csv