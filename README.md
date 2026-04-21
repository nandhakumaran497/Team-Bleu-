# Project Bleu

A full-stack contact manager — **C++ HTTP backend** (hash table + JSON persistence) and **HTML/CSS/JS frontend**.

```
contact-management-system/
├── backend/
│   ├── main.cpp            ← HTTP server + all routes
│   ├── hash_table.h        ← HashTable class (chaining, O(1) avg)
│   └── contact_manager.h  ← ContactManager (CRUD + JSON I/O)
├── frontend/
│   ├── index.html
│   ├── style.css
│   └── script.js          ← fetch() calls to backend
└── database/
    └── contacts.json      ← flat-file database
```

---

## Build & Run

### 1. Compile the backend

**Linux / macOS:**
```bash
cd backend
g++ -std=c++17 -o server main.cpp -lpthread
```

**Windows (MinGW):**
```bash
cd backend
g++ -std=c++17 -o server.exe main.cpp -lws2_32
```

### 2. Start the server
```bash
# From the backend/ directory
./server        # Linux/macOS
server.exe      # Windows
```
Output: `Server running at http://localhost:8080`

### 3. Open the frontend
Open `frontend/index.html` in any browser. No build step needed.

---

## API Reference

| Method | Endpoint                | Description              |
|--------|-------------------------|--------------------------|
| GET    | /api/contacts           | List all (sorted A→Z)    |
| POST   | /api/contacts           | Add a contact            |
| GET    | /api/contacts/:id       | Get by ID                |
| PUT    | /api/contacts/:id       | Update contact           |
| DELETE | /api/contacts/:id       | Delete contact           |
| GET    | /api/search?q=query     | Search by name or phone  |

### POST / PUT body (JSON)
```json
{
  "name":    "Alice Johnson",
  "phone":   "9876543210",
  "email":   "alice@example.com",
  "address": "Chennai, Tamil Nadu"
}
```

---

## Data Structures Used

- **Hash Table** (separate chaining, size 128) — O(1) average insert/search/delete
- **Linked List** — per-bucket chaining for collision resolution
- **Vector + std::sort** — alphabetical display in O(n log n)

---

## Hash Function (djb2-style)
```cpp
int hash(const std::string& key) {
    unsigned long h = 5381;
    for (char c : key) h = ((h << 5) + h) + tolower(c);
    return h % TABLE_SIZE;
}
```
