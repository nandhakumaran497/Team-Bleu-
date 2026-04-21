#pragma once
#include "hash_table.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <chrono>

// ─── Minimal JSON helpers (no external lib) ──────────────────────────────────

static std::string jsonEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if      (c == '"')  r += "\\\"";
        else if (c == '\\') r += "\\\\";
        else if (c == '\n') r += "\\n";
        else if (c == '\r') r += "\\r";
        else if (c == '\t') r += "\\t";
        else r += c;
    }
    return r;
}

static std::string jsonUnescape(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            if      (s[i] == '"')  r += '"';
            else if (s[i] == '\\') r += '\\';
            else if (s[i] == 'n')  r += '\n';
            else if (s[i] == 'r')  r += '\r';
            else if (s[i] == 't')  r += '\t';
            else r += s[i];
        } else {
            r += s[i];
        }
    }
    return r;
}

// Extract value of a JSON string field: "key": "value"
static std::string extractField(const std::string& json, const std::string& key) {
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos);
    if (pos == std::string::npos) return "";
    size_t start = pos + 1;
    size_t end = start;
    while (end < json.size()) {
        if (json[end] == '\\') { end += 2; continue; }
        if (json[end] == '"') break;
        ++end;
    }
    return jsonUnescape(json.substr(start, end - start));
}

static std::string contactToJson(const Contact& c, const std::string& indent = "    ") {
    return indent + "{\n"
        + indent + "  \"id\": \""      + jsonEscape(c.id)      + "\",\n"
        + indent + "  \"name\": \""    + jsonEscape(c.name)    + "\",\n"
        + indent + "  \"phone\": \""   + jsonEscape(c.phone)   + "\",\n"
        + indent + "  \"email\": \""   + jsonEscape(c.email)   + "\",\n"
        + indent + "  \"address\": \"" + jsonEscape(c.address) + "\"\n"
        + indent + "}";
}

// ─── ContactManager ───────────────────────────────────────────────────────────
class ContactManager {
public:
    explicit ContactManager(const std::string& dbPath) : dbPath(dbPath) {
        loadFromFile();
    }

    // ── CRUD ──────────────────────────────────────────────────────────────────

    Contact addContact(const std::string& name, const std::string& phone,
                       const std::string& email, const std::string& address) {
        Contact c;
        c.id      = generateId();
        c.name    = name;
        c.phone   = phone;
        c.email   = email;
        c.address = address;
        ht.insert(c);
        saveToFile();
        return c;
    }

    std::vector<Contact> getAll() const { return ht.getAllSorted(); }

    std::vector<Contact> search(const std::string& query) const {
        // try name first, merge with phone results (deduplicate by id)
        auto byName  = ht.searchByName(query);
        auto byPhone = ht.searchByPhone(query);
        for (auto& c : byPhone) {
            bool found = false;
            for (auto& x : byName) if (x.id == c.id) { found = true; break; }
            if (!found) byName.push_back(c);
        }
        return byName;
    }

    Contact* getById(const std::string& id) { return ht.getById(id); }

    bool updateContact(const std::string& id, const std::string& name,
                       const std::string& phone, const std::string& email,
                       const std::string& address) {
        Contact* c = ht.getById(id);
        if (!c) return false;
        // Re-insert with new name (hash may change)
        ht.deleteById(id);
        Contact updated{id, name, phone, email, address};
        ht.insert(updated);
        saveToFile();
        return true;
    }

    bool deleteContact(const std::string& id) {
        bool ok = ht.deleteById(id);
        if (ok) saveToFile();
        return ok;
    }

    // ── Persistence ───────────────────────────────────────────────────────────

    void loadFromFile() {
        ht.clear();
        std::ifstream f(dbPath);
        if (!f.is_open()) return;
        std::string content((std::istreambuf_iterator<char>(f)),
                             std::istreambuf_iterator<char>());
        // Parse array of contact objects
        size_t pos = 0;
        while (true) {
            size_t start = content.find('{', pos);
            if (start == std::string::npos) break;
            // Find matching closing brace
            int depth = 0; size_t end = start;
            for (; end < content.size(); ++end) {
                if (content[end] == '{') ++depth;
                else if (content[end] == '}') { --depth; if (depth == 0) break; }
            }
            std::string obj = content.substr(start, end - start + 1);
            Contact c;
            c.id      = extractField(obj, "id");
            c.name    = extractField(obj, "name");
            c.phone   = extractField(obj, "phone");
            c.email   = extractField(obj, "email");
            c.address = extractField(obj, "address");
            if (!c.id.empty() && !c.name.empty()) ht.insert(c);
            pos = end + 1;
        }
    }

    void saveToFile() const {
        auto all = ht.getAllSorted();
        std::ofstream f(dbPath);
        f << "{\n  \"contacts\": [\n";
        for (size_t i = 0; i < all.size(); ++i) {
            f << contactToJson(all[i]);
            if (i + 1 < all.size()) f << ",";
            f << "\n";
        }
        f << "  ]\n}\n";
    }

private:
    HashTable   ht;
    std::string dbPath;

    std::string generateId() const {
        auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        return std::to_string(now);
    }
};
