#pragma once
#include <string>
#include <vector>
#include <list>
#include <algorithm>
#include <functional>

// ─── Contact struct ───────────────────────────────────────────────────────────
struct Contact {
    std::string id;
    std::string name;
    std::string phone;
    std::string email;
    std::string address;
};

// ─── HashTable with separate chaining ────────────────────────────────────────
class HashTable {
public:
    static const int TABLE_SIZE = 128;

    HashTable() : table(TABLE_SIZE) {}

    // djb2-style hash on lowercase name
    int hash(const std::string& key) const {
        unsigned long h = 5381;
        for (char c : key) h = ((h << 5) + h) + (unsigned char)tolower(c);
        return (int)(h % TABLE_SIZE);
    }

    void insert(const Contact& c) {
        int idx = hash(c.name);
        // update if same id exists
        for (auto& existing : table[idx]) {
            if (existing.id == c.id) { existing = c; return; }
        }
        table[idx].push_back(c);
    }

    // Search by name (case-insensitive)
    std::vector<Contact> searchByName(const std::string& name) const {
        std::vector<Contact> results;
        std::string lname = toLower(name);
        for (auto& bucket : table)
            for (auto& c : bucket)
                if (toLower(c.name).find(lname) != std::string::npos)
                    results.push_back(c);
        return results;
    }

    // Search by phone
    std::vector<Contact> searchByPhone(const std::string& phone) const {
        std::vector<Contact> results;
        for (auto& bucket : table)
            for (auto& c : bucket)
                if (c.phone.find(phone) != std::string::npos)
                    results.push_back(c);
        return results;
    }

    // Get by exact id
    Contact* getById(const std::string& id) {
        for (auto& bucket : table)
            for (auto& c : bucket)
                if (c.id == id) return &c;
        return nullptr;
    }

    bool deleteById(const std::string& id) {
        for (auto& bucket : table) {
            for (auto it = bucket.begin(); it != bucket.end(); ++it) {
                if (it->id == id) { bucket.erase(it); return true; }
            }
        }
        return false;
    }

    // Return all contacts sorted alphabetically
    std::vector<Contact> getAllSorted() const {
        std::vector<Contact> all;
        for (auto& bucket : table)
            for (auto& c : bucket)
                all.push_back(c);
        std::sort(all.begin(), all.end(),
            [](const Contact& a, const Contact& b) {
                std::string la = a.name, lb = b.name;
                std::transform(la.begin(), la.end(), la.begin(), ::tolower);
                std::transform(lb.begin(), lb.end(), lb.begin(), ::tolower);
                return la < lb;
            });
        return all;
    }

    void clear() {
        for (auto& bucket : table) bucket.clear();
    }

private:
    std::vector<std::list<Contact>> table;

    static std::string toLower(const std::string& s) {
        std::string r = s;
        std::transform(r.begin(), r.end(), r.begin(), ::tolower);
        return r;
    }
};
