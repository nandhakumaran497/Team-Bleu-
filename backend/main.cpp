/*
 * Contact Management System — C++ HTTP Backend
 * Runs on http://localhost:8080
 *
 * Routes:
 *   GET    /api/contacts          → list all (sorted A-Z)
 *   POST   /api/contacts          → add contact
 *   GET    /api/contacts/:id      → get by id
 *   PUT    /api/contacts/:id      → update contact
 *   DELETE /api/contacts/:id      → delete contact
 *   GET    /api/search?q=<query>  → search by name or phone
 *
 * Build:
 *   g++ -std=c++17 -o server main.cpp -lpthread
 *
 * Windows (MinGW):
 *   g++ -std=c++17 -o server.exe main.cpp -lws2_32
 */

#include <iostream>
#include <string>
#include <sstream>
#include <thread>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #pragma comment(lib, "ws2_32.lib")
  typedef int socklen_t;
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <unistd.h>
  #define SOCKET int
  #define INVALID_SOCKET -1
  #define closesocket close
#endif

#include "contact_manager.h"

// ─── Path to database (relative to where server is run) ──────────────────────
#define DB_PATH "../database/contacts.json"
#define PORT    8080

ContactManager* gManager = nullptr;

// ─── HTTP helpers ─────────────────────────────────────────────────────────────

std::string urlDecode(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int val;
            std::istringstream ss(s.substr(i + 1, 2));
            ss >> std::hex >> val;
            r += (char)val;
            i += 2;
        } else if (s[i] == '+') {
            r += ' ';
        } else {
            r += s[i];
        }
    }
    return r;
}

std::string getQueryParam(const std::string& query, const std::string& key) {
    std::string search = key + "=";
    size_t pos = query.find(search);
    if (pos == std::string::npos) return "";
    pos += search.size();
    size_t end = query.find('&', pos);
    return urlDecode(end == std::string::npos ? query.substr(pos) : query.substr(pos, end - pos));
}

// Build HTTP response
std::string httpResponse(int code, const std::string& body,
                         const std::string& contentType = "application/json") {
    std::string status;
    switch (code) {
        case 200: status = "200 OK"; break;
        case 201: status = "201 Created"; break;
        case 204: status = "204 No Content"; break;
        case 400: status = "400 Bad Request"; break;
        case 404: status = "404 Not Found"; break;
        default:  status = "500 Internal Server Error";
    }
    std::ostringstream r;
    r << "HTTP/1.1 " << status << "\r\n"
      << "Content-Type: " << contentType << "; charset=utf-8\r\n"
      << "Access-Control-Allow-Origin: *\r\n"
      << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
      << "Access-Control-Allow-Headers: Content-Type\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Connection: close\r\n\r\n"
      << body;
    return r.str();
}

std::string contactJson(const Contact& c) {
    return "{"
        "\"id\":\""      + jsonEscape(c.id)      + "\","
        "\"name\":\""    + jsonEscape(c.name)    + "\","
        "\"phone\":\""   + jsonEscape(c.phone)   + "\","
        "\"email\":\""   + jsonEscape(c.email)   + "\","
        "\"address\":\"" + jsonEscape(c.address) + "\""
        "}";
}

std::string contactsArrayJson(const std::vector<Contact>& contacts) {
    std::string r = "[";
    for (size_t i = 0; i < contacts.size(); ++i) {
        r += contactJson(contacts[i]);
        if (i + 1 < contacts.size()) r += ",";
    }
    return r + "]";
}

// ─── Request parser ───────────────────────────────────────────────────────────

struct Request {
    std::string method;
    std::string path;
    std::string query;
    std::string body;
};

Request parseRequest(const std::string& raw) {
    Request req;
    std::istringstream ss(raw);
    std::string line;
    std::getline(ss, line);
    // Parse first line: METHOD /path?query HTTP/1.1
    std::istringstream firstLine(line);
    std::string fullPath;
    firstLine >> req.method >> fullPath;
    size_t qpos = fullPath.find('?');
    if (qpos != std::string::npos) {
        req.path  = fullPath.substr(0, qpos);
        req.query = fullPath.substr(qpos + 1);
    } else {
        req.path = fullPath;
    }
    // Skip headers, get body
    bool inBody = false;
    std::string bodyAccum;
    while (std::getline(ss, line)) {
        if (line == "\r" || line.empty()) { inBody = true; continue; }
        if (inBody) bodyAccum += line + "\n";
    }
    req.body = bodyAccum;
    return req;
}

// ─── Route handler ────────────────────────────────────────────────────────────

std::string handleRequest(const Request& req) {
    // Preflight CORS
    if (req.method == "OPTIONS") {
        return httpResponse(204, "");
    }

    // /api/search?q=...
    if (req.path == "/api/search") {
        std::string q = getQueryParam(req.query, "q");
        if (q.empty()) return httpResponse(400, "{\"error\":\"Missing query parameter q\"}");
        auto results = gManager->search(q);
        return httpResponse(200, "{\"contacts\":" + contactsArrayJson(results) + "}");
    }

    // /api/contacts
    if (req.path == "/api/contacts" || req.path == "/api/contacts/") {
        if (req.method == "GET") {
            auto all = gManager->getAll();
            return httpResponse(200, "{\"contacts\":" + contactsArrayJson(all) + "}");
        }
        if (req.method == "POST") {
            // Parse body fields
            std::string name    = extractField(req.body, "name");
            std::string phone   = extractField(req.body, "phone");
            std::string email   = extractField(req.body, "email");
            std::string address = extractField(req.body, "address");
            if (name.empty() || phone.empty())
                return httpResponse(400, "{\"error\":\"name and phone are required\"}");
            Contact c = gManager->addContact(name, phone, email, address);
            return httpResponse(201, "{\"contact\":" + contactJson(c) + "}");
        }
    }

    // /api/contacts/:id
    if (req.path.find("/api/contacts/") == 0) {
        std::string id = req.path.substr(std::string("/api/contacts/").size());
        if (id.empty()) return httpResponse(400, "{\"error\":\"Missing contact id\"}");

        if (req.method == "GET") {
            Contact* c = gManager->getById(id);
            if (!c) return httpResponse(404, "{\"error\":\"Contact not found\"}");
            return httpResponse(200, "{\"contact\":" + contactJson(*c) + "}");
        }
        if (req.method == "PUT") {
            std::string name    = extractField(req.body, "name");
            std::string phone   = extractField(req.body, "phone");
            std::string email   = extractField(req.body, "email");
            std::string address = extractField(req.body, "address");
            if (name.empty() || phone.empty())
                return httpResponse(400, "{\"error\":\"name and phone are required\"}");
            bool ok = gManager->updateContact(id, name, phone, email, address);
            if (!ok) return httpResponse(404, "{\"error\":\"Contact not found\"}");
            Contact* c = gManager->getById(id);
            return httpResponse(200, "{\"contact\":" + contactJson(*c) + "}");
        }
        if (req.method == "DELETE") {
            bool ok = gManager->deleteContact(id);
            if (!ok) return httpResponse(404, "{\"error\":\"Contact not found\"}");
            return httpResponse(200, "{\"message\":\"Contact deleted\"}");
        }
    }

    return httpResponse(404, "{\"error\":\"Route not found\"}");
}

// ─── Connection handler (runs in thread) ─────────────────────────────────────

void handleClient(SOCKET clientSock) {
    char buffer[8192] = {0};
    int bytesRead = recv(clientSock, buffer, sizeof(buffer) - 1, 0);
    if (bytesRead > 0) {
        std::string raw(buffer, bytesRead);
        Request req = parseRequest(raw);
        std::string response = handleRequest(req);
        send(clientSock, response.c_str(), (int)response.size(), 0);
    }
    closesocket(clientSock);
}

// ─── Main ─────────────────────────────────────────────────────────────────────

int main() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif

    gManager = new ContactManager(DB_PATH);
    std::cout << "Contacts loaded from " << DB_PATH << std::endl;

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == INVALID_SOCKET) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    int opt = 1;
#ifdef _WIN32
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(PORT);

    if (bind(serverSock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "Bind failed on port " << PORT << "\n";
        return 1;
    }

    listen(serverSock, 10);
    std::cout << "Server running at http://localhost:" << PORT << "\n";
    std::cout << "Press Ctrl+C to stop.\n\n";

    while (true) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        SOCKET clientSock = accept(serverSock, (sockaddr*)&clientAddr, &clientLen);
        if (clientSock == INVALID_SOCKET) continue;
        std::thread(handleClient, clientSock).detach();
    }

    closesocket(serverSock);
    delete gManager;
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
