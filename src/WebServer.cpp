// ============================================================
// WebServer.cpp — Lightweight localhost HTTP/1.1 server
//
// Uses Windows Winsock2 on 127.0.0.1 (localhost only).
// Keeps all cryptography and vault business logic inside the
// C++ backend classes while serving the HTML/CSS/JS frontend.
// ============================================================

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>

#include "WebServer.h"
#include "FileTypeManager.h"
#include "CryptoManager.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace std;
namespace fs = std::filesystem;

namespace {

string toLowerStr(string s) {
    for (size_t i = 0; i < s.size(); i++) {
        s[i] = static_cast<char>(tolower(static_cast<unsigned char>(s[i])));
    }
    return s;
}

string urlDecode(const string& input) {
    string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); i++) {
        if (input[i] == '%' && i + 2 < input.size()) {
            string hex = input.substr(i + 1, 2);
            char* endPtr = nullptr;
            long val = strtol(hex.c_str(), &endPtr, 16);
            if (endPtr == hex.c_str() + 2) {
                out += static_cast<char>(val);
                i += 2;
                continue;
            }
        } else if (input[i] == '+') {
            out += ' ';
            continue;
        }
        out += input[i];
    }
    return out;
}

string getQueryParam(const string& query, const string& key) {
    istringstream ss(query);
    string pair;
    while (getline(ss, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq == string::npos) continue;
        if (urlDecode(pair.substr(0, eq)) == key) {
            return urlDecode(pair.substr(eq + 1));
        }
    }
    return "";
}

string jsonEscape(const string& s) {
    string out;
    out.reserve(s.size() + 8);
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else if (c < 0x80) {
                    out += static_cast<char>(c);
                } else {
                    // Validate multi-byte UTF-8 sequence; convert stray Latin-1 bytes safely
                    size_t seqLen = 0;
                    if ((c & 0xE0) == 0xC0) seqLen = 2;
                    else if ((c & 0xF0) == 0xE0) seqLen = 3;
                    else if ((c & 0xF8) == 0xF0) seqLen = 4;

                    bool validUtf8 = (seqLen >= 2 && i + seqLen <= s.size());
                    if (validUtf8) {
                        for (size_t k = 1; k < seqLen; k++) {
                            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) {
                                validUtf8 = false;
                                break;
                            }
                        }
                    }

                    if (validUtf8) {
                        out.append(s, i, seqLen);
                        i += seqLen - 1;
                    } else {
                        out += static_cast<char>(0xC0 | (c >> 6));
                        out += static_cast<char>(0x80 | (c & 0x3F));
                    }
                }
        }
    }
    return out;
}

// Extracts a string value for a flat JSON key like {"username":"alice"}
string extractJsonString(const string& json, const string& key) {
    string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    while (pos != string::npos) {
        size_t colon = pos + pattern.size();
        while (colon < json.size() && isspace(static_cast<unsigned char>(json[colon]))) colon++;
        if (colon < json.size() && json[colon] == ':') {
            size_t valStart = colon + 1;
            while (valStart < json.size() && isspace(static_cast<unsigned char>(json[valStart]))) valStart++;
            if (valStart < json.size() && json[valStart] == '"') {
                string val;
                for (size_t i = valStart + 1; i < json.size(); i++) {
                    char c = json[i];
                    if (c == '\\' && i + 1 < json.size()) {
                        char next = json[i + 1];
                        if (next == 'n') val += '\n';
                        else if (next == 'r') val += '\r';
                        else if (next == 't') val += '\t';
                        else val += next;
                        i++;
                    } else if (c == '"') {
                        return val;
                    } else {
                        val += c;
                    }
                }
            }
            break;
        }
        pos = json.find(pattern, pos + pattern.size());
    }
    return "";
}

string vaultFileToJson(const VaultFile& f) {
    ostringstream os;
    os << "{"
       << "\"id\":\"" << jsonEscape(f.getUniqueId()) << "\","
       << "\"originalName\":\"" << jsonEscape(f.getOriginalFilename()) << "\","
       << "\"typeGroup\":\"" << jsonEscape(FileTypeManager::getTypeGroup(f.getOriginalFilename())) << "\","
       << "\"extension\":\"" << jsonEscape(FileTypeManager::getExtension(f.getOriginalFilename())) << "\","
       << "\"category\":\"" << jsonEscape(f.getCategory()) << "\","
       << "\"uploadDate\":\"" << jsonEscape(f.getUploadDate()) << "\","
       << "\"fileSize\":" << f.getFileSize()
       << "}";
    return os.str();
}

string previewDataToJson(const FilePreviewService::PreviewData& preview) {
    ostringstream os;
    os << "{"
       << "\"mode\":\"" << jsonEscape(preview.mode) << "\","
       << "\"textContent\":\"" << jsonEscape(preview.textContent) << "\","
       << "\"note\":\"" << jsonEscape(preview.note) << "\","
       << "\"tableHeaders\":[";
    for (size_t i = 0; i < preview.tableHeaders.size(); i++) {
        if (i > 0) os << ",";
        os << "\"" << jsonEscape(preview.tableHeaders[i]) << "\"";
    }
    os << "],\"tableRows\":[";
    for (size_t r = 0; r < preview.tableRows.size(); r++) {
        if (r > 0) os << ",";
        os << "[";
        for (size_t c = 0; c < preview.tableRows[r].size(); c++) {
            if (c > 0) os << ",";
            os << "\"" << jsonEscape(preview.tableRows[r][c]) << "\"";
        }
        os << "]";
    }
    os << "],\"details\":[";
    for (size_t i = 0; i < preview.details.size(); i++) {
        if (i > 0) os << ",";
        os << "{\"label\":\"" << jsonEscape(preview.details[i].first)
           << "\",\"value\":\"" << jsonEscape(preview.details[i].second) << "\"}";
    }
    os << "]}";
    return os.str();
}

string getStaticMimeType(const string& path) {
    string ext = FileTypeManager::getExtension(path);
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css")  return "text/css; charset=utf-8";
    if (ext == ".js")   return "application/javascript; charset=utf-8";
    if (ext == ".svg")  return "image/svg+xml";
    if (ext == ".png")  return "image/png";
    if (ext == ".ico")  return "image/x-icon";
    return "application/octet-stream";
}

} // namespace

WebServer::WebServer(SecureStudentVault& backendRef,
                     const string& frontendPath,
                     int listenPort)
    : backend(backendRef), frontendDir(frontendPath), port(listenPort), running(false) {
}

int WebServer::getPort() const {
    return port;
}

bool WebServer::readHttpRequest(uintptr_t clientSocket, HttpRequest& outReq) {
    SOCKET sock = static_cast<SOCKET>(clientSocket);
    string rawBuffer;
    char chunk[4096];
    size_t headerEnd = string::npos;

    while (true) {
        int received = recv(sock, chunk, sizeof(chunk), 0);
        if (received <= 0) return false;
        rawBuffer.append(chunk, static_cast<size_t>(received));
        headerEnd = rawBuffer.find("\r\n\r\n");
        if (headerEnd != string::npos) break;
        if (rawBuffer.size() > 65536) return false;
    }

    string headerText = rawBuffer.substr(0, headerEnd);
    string initialBody = rawBuffer.substr(headerEnd + 4);

    istringstream hStream(headerText);
    string requestLine;
    if (!getline(hStream, requestLine)) return false;
    if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

    istringstream rlStream(requestLine);
    string fullTarget;
    rlStream >> outReq.method >> fullTarget;
    if (outReq.method.empty() || fullTarget.empty()) return false;

    size_t qPos = fullTarget.find('?');
    if (qPos != string::npos) {
        outReq.path = fullTarget.substr(0, qPos);
        outReq.query = fullTarget.substr(qPos + 1);
    } else {
        outReq.path = fullTarget;
    }

    string line;
    size_t contentLength = 0;
    while (getline(hStream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t colon = line.find(':');
        if (colon == string::npos) continue;
        string name = toLowerStr(line.substr(0, colon));
        string val = line.substr(colon + 1);
        size_t first = val.find_first_not_of(" \t");
        val = (first == string::npos) ? "" : val.substr(first);
        outReq.headers[name] = val;
        if (name == "content-length") {
            try { contentLength = static_cast<size_t>(stoull(val)); }
            catch (...) { contentLength = 0; }
        }
    }

    // Cap single upload at 100 MB for safety
    if (contentLength > 100 * 1024 * 1024) return false;

    outReq.body.assign(initialBody.begin(), initialBody.end());
    while (outReq.body.size() < contentLength) {
        int received = recv(sock, chunk, sizeof(chunk), 0);
        if (received <= 0) break;
        outReq.body.insert(outReq.body.end(),
                           reinterpret_cast<unsigned char*>(chunk),
                           reinterpret_cast<unsigned char*>(chunk) + received);
    }
    if (outReq.body.size() > contentLength) {
        outReq.body.resize(contentLength);
    }

    return true;
}

void WebServer::sendHttpResponse(uintptr_t clientSocket, const HttpResponse& res) {
    SOCKET sock = static_cast<SOCKET>(clientSocket);
    ostringstream header;
    header << "HTTP/1.1 " << res.statusCode << " " << res.statusText << "\r\n"
           << "Content-Type: " << res.contentType << "\r\n"
           << "Content-Length: " << res.body.size() << "\r\n"
           << "Connection: close\r\n";

    for (size_t i = 0; i < res.extraHeaders.size(); i++) {
        header << res.extraHeaders[i] << "\r\n";
    }
    header << "\r\n";

    string headerStr = header.str();
    send(sock, headerStr.data(), static_cast<int>(headerStr.size()), 0);

    size_t sentTotal = 0;
    while (sentTotal < res.body.size()) {
        int chunkLen = static_cast<int>(min(res.body.size() - sentTotal, static_cast<size_t>(65536)));
        int sent = send(sock,
                        reinterpret_cast<const char*>(res.body.data() + sentTotal),
                        chunkLen, 0);
        if (sent <= 0) break;
        sentTotal += static_cast<size_t>(sent);
    }
}

WebServer::HttpResponse WebServer::serveStaticFile(const string& urlPath) {
    string relPath = (urlPath == "/") ? "index.html" : urlPath.substr(1);

    // Block path traversal attempts
    if (relPath.find("..") != string::npos || relPath.find('\\') != string::npos) {
        string msg = "Forbidden";
        return { 403, "Forbidden", "text/plain", {}, vector<unsigned char>(msg.begin(), msg.end()) };
    }

    fs::path filePath = fs::path(frontendDir) / relPath;
    if (!fs::exists(filePath) || !fs::is_regular_file(filePath)) {
        string msg = "Not Found";
        return { 404, "Not Found", "text/plain", {}, vector<unsigned char>(msg.begin(), msg.end()) };
    }

    ifstream inFile(filePath, ios::binary);
    inFile.seekg(0, ios::end);
    size_t sz = static_cast<size_t>(inFile.tellg());
    inFile.seekg(0, ios::beg);

    vector<unsigned char> bytes(sz);
    if (sz > 0) {
        inFile.read(reinterpret_cast<char*>(bytes.data()), static_cast<streamsize>(sz));
    }
    inFile.close();

    return { 200, "OK", getStaticMimeType(relPath), {}, move(bytes) };
}

WebServer::HttpResponse WebServer::handleApiRequest(HttpRequest& req) {
    auto jsonReply = [](int code, const string& statusText, const string& json) -> HttpResponse {
        return {
            code, statusText, "application/json; charset=utf-8",
            { "Cache-Control: no-store" },
            vector<unsigned char>(json.begin(), json.end())
        };
    };

    string bodyStr(req.body.begin(), req.body.end());

    // ── Session Status ──────────────────────────────────────
    if (req.method == "GET" && req.path == "/api/session") {
        ostringstream os;
        if (backend.isLoggedIn()) {
            User u = backend.getCurrentUser();
            os << "{\"loggedIn\":true,"
               << "\"username\":\"" << jsonEscape(u.getUsername()) << "\","
               << "\"fullName\":\"" << jsonEscape(u.getFullName()) << "\","
               << "\"registrationDate\":\"" << jsonEscape(u.getRegistrationDate()) << "\"}";
        } else {
            os << "{\"loggedIn\":false}";
        }
        return jsonReply(200, "OK", os.str());
    }

    // ── Register ────────────────────────────────────────────
    if (req.method == "POST" && req.path == "/api/register") {
        string username = extractJsonString(bodyStr, "username");
        string fullName = extractJsonString(bodyStr, "fullName");
        string password = extractJsonString(bodyStr, "password");
        string msg;
        bool ok = backend.registerUser(username, fullName, password, msg);

        CryptoManager::secureClear(password);
        CryptoManager::secureClear(bodyStr);
        CryptoManager::secureClear(req.body);

        string json = string("{\"ok\":") + (ok ? "true" : "false") +
                      ",\"message\":\"" + jsonEscape(msg) + "\"}";
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request", json);
    }

    // ── Login ───────────────────────────────────────────────
    if (req.method == "POST" && req.path == "/api/login") {
        string username = extractJsonString(bodyStr, "username");
        string password = extractJsonString(bodyStr, "password");
        string msg;
        bool ok = backend.login(username, password, msg);

        CryptoManager::secureClear(password);
        CryptoManager::secureClear(bodyStr);
        CryptoManager::secureClear(req.body);

        ostringstream os;
        os << "{\"ok\":" << (ok ? "true" : "false")
           << ",\"message\":\"" << jsonEscape(msg) << "\"";
        if (ok) {
            User u = backend.getCurrentUser();
            os << ",\"user\":{\"username\":\"" << jsonEscape(u.getUsername())
               << "\",\"fullName\":\"" << jsonEscape(u.getFullName()) << "\"}";
        }
        os << "}";
        return jsonReply(ok ? 200 : 401, ok ? "OK" : "Unauthorized", os.str());
    }

    // ── Logout ──────────────────────────────────────────────
    if (req.method == "POST" && req.path == "/api/logout") {
        backend.logout();
        return jsonReply(200, "OK", "{\"ok\":true,\"message\":\"Logged out and keys cleared.\"}");
    }

    // ── Supported File Types (Public) ───────────────────────
    if (req.method == "GET" && req.path == "/api/supported-types") {
        const auto& groups = FileTypeManager::getSupportedGroups();
        ostringstream os;
        os << "{\"groups\":[";
        for (size_t i = 0; i < groups.size(); i++) {
            if (i > 0) os << ",";
            os << "{\"category\":\"" << jsonEscape(groups[i].categoryName) << "\",\"extensions\":[";
            for (size_t j = 0; j < groups[i].extensions.size(); j++) {
                if (j > 0) os << ",";
                os << "\"" << jsonEscape(groups[i].extensions[j]) << "\"";
            }
            os << "]}";
        }
        os << "]}";
        return jsonReply(200, "OK", os.str());
    }

    // All endpoints below require an authenticated session
    if (!backend.isLoggedIn()) {
        CryptoManager::secureClear(bodyStr);
        CryptoManager::secureClear(req.body);
        return jsonReply(401, "Unauthorized", "{\"ok\":false,\"message\":\"Please log in first.\"}");
    }

    // ── List / Search Vault Files ───────────────────────────
    if (req.method == "GET" && (req.path == "/api/files" || req.path == "/api/files/search")) {
        vector<VaultFile> files = (req.path == "/api/files/search")
            ? backend.searchFiles(getQueryParam(req.query, "by"), getQueryParam(req.query, "q"))
            : backend.getAllFiles();

        ostringstream os;
        os << "{\"ok\":true,\"files\":[";
        for (size_t i = 0; i < files.size(); i++) {
            if (i > 0) os << ",";
            os << vaultFileToJson(files[i]);
        }
        os << "]}";
        return jsonReply(200, "OK", os.str());
    }

    // ── Import Uploaded File (Binary Body) ──────────────────
    if (req.method == "POST" && req.path == "/api/files/import") {
        string fileName = urlDecode(req.headers["x-file-name"]);
        string category = urlDecode(req.headers["x-category"]);

        VaultFile imported;
        string msg;
        bool ok = backend.importUploadedFile(fileName, req.body, category, imported, msg);
        CryptoManager::secureClear(req.body);

        ostringstream os;
        os << "{\"ok\":" << (ok ? "true" : "false")
           << ",\"message\":\"" << jsonEscape(msg) << "\"";
        if (ok) os << ",\"file\":" << vaultFileToJson(imported);
        os << "}";
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request", os.str());
    }

    // ── Preview File Contents (In-Memory) ───────────────────
    if (req.method == "GET" && req.path == "/api/files/preview") {
        string id = getQueryParam(req.query, "id");
        VaultFile info;
        FilePreviewService::PreviewData preview;
        string msg;

        if (!backend.previewFile(id, info, preview, msg)) {
            return jsonReply(400, "Bad Request",
                             "{\"ok\":false,\"message\":\"" + jsonEscape(msg) + "\"}");
        }

        ostringstream os;
        os << "{\"ok\":true,"
           << "\"file\":" << vaultFileToJson(info) << ","
           << "\"preview\":" << previewDataToJson(preview) << "}";
        return jsonReply(200, "OK", os.str());
    }

    // ── Stream Decrypted File Bytes (Browser Preview or Export Download) ──
    if (req.method == "GET" && req.path == "/api/files/raw") {
        string id = getQueryParam(req.query, "id");
        bool download = (getQueryParam(req.query, "download") == "1");

        VaultFile info;
        vector<unsigned char> plainData;
        string msg;
        if (!backend.getDecryptedBytes(id, download, info, plainData, msg)) {
            CryptoManager::secureClear(plainData);
            return jsonReply(400, "Bad Request",
                             "{\"ok\":false,\"message\":\"" + jsonEscape(msg) + "\"}");
        }

        HttpResponse res;
        res.statusCode = 200;
        res.statusText = "OK";
        res.contentType = FileTypeManager::getMimeType(info.getOriginalFilename());
        res.extraHeaders = {
            "Cache-Control: no-store",
            "X-Content-Type-Options: nosniff"
        };
        if (download) {
            res.extraHeaders.push_back(
                "Content-Disposition: attachment; filename=\"" + info.getOriginalFilename() + "\"");
        }
        res.body = move(plainData);
        return res;
    }

    // ── Share File with Desktop/Browser Apps (Works for ALL 41 Types) ──
    if (req.method == "POST" && req.path == "/api/files/share-app") {
        string id = extractJsonString(bodyStr, "id");
        VaultFile info;
        bool copiedToClipboard = false;
        string msg;
        bool ok = backend.shareFileWithApp(id, info, copiedToClipboard, msg);
        ostringstream os;
        os << "{\"ok\":" << (ok ? "true" : "false")
           << ",\"originalName\":\"" << jsonEscape(info.getOriginalFilename()) << "\""
           << ",\"copiedToClipboard\":" << (copiedToClipboard ? "true" : "false")
           << ",\"message\":\"" << jsonEscape(msg) << "\"}";
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request", os.str());
    }

    if (req.method == "POST" && req.path == "/api/files/share-reveal") {
        string originalName = extractJsonString(bodyStr, "originalName");
        string msg;
        bool ok = backend.revealSharedFile(originalName, msg);
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request",
                         string("{\"ok\":") + (ok ? "true" : "false") +
                         ",\"message\":\"" + jsonEscape(msg) + "\"}");
    }

    // ── Verify Vault Integrity (AEAD Tag Check) ─────────────
    if (req.method == "POST" && req.path == "/api/verify-integrity") {
        int verified = 0, failed = 0;
        string msg;
        bool ok = backend.verifyIntegrity(verified, failed, msg);
        ostringstream os;
        os << "{\"ok\":" << (ok ? "true" : "false")
           << ",\"verifiedCount\":" << verified
           << ",\"failedCount\":" << failed
           << ",\"message\":\"" << jsonEscape(msg) << "\"}";
        return jsonReply(200, "OK", os.str());
    }

    // ── Delete File from Vault ──────────────────────────────
    if (req.method == "POST" && req.path == "/api/files/delete") {
        string id = extractJsonString(bodyStr, "id");
        string msg;
        bool ok = backend.deleteFile(id, msg);
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request",
                         string("{\"ok\":") + (ok ? "true" : "false") +
                         ",\"message\":\"" + jsonEscape(msg) + "\"}");
    }

    // ── Encrypted Activity History ──────────────────────────
    if (req.method == "GET" && req.path == "/api/history") {
        auto entries = backend.getHistory();
        ostringstream os;
        os << "{\"ok\":true,\"history\":[";
        for (size_t i = 0; i < entries.size(); i++) {
            if (i > 0) os << ",";
            os << "{"
               << "\"action\":\"" << jsonEscape(entries[i].action) << "\","
               << "\"timestamp\":\"" << jsonEscape(entries[i].timestamp) << "\","
               << "\"fileId\":\"" << jsonEscape(entries[i].fileId) << "\","
               << "\"originalName\":\"" << jsonEscape(entries[i].originalName) << "\","
               << "\"category\":\"" << jsonEscape(entries[i].category) << "\","
               << "\"fileSize\":" << entries[i].fileSize
               << "}";
        }
        os << "]}";
        return jsonReply(200, "OK", os.str());
    }

    // ── Categories ──────────────────────────────────────────
    if (req.method == "GET" && req.path == "/api/categories") {
        auto cats = backend.getCategories();
        ostringstream os;
        os << "{\"ok\":true,\"categories\":[";
        for (size_t i = 0; i < cats.size(); i++) {
            if (i > 0) os << ",";
            os << "\"" << jsonEscape(cats[i]) << "\"";
        }
        os << "]}";
        return jsonReply(200, "OK", os.str());
    }

    if (req.method == "POST" && req.path == "/api/categories/add") {
        string name = extractJsonString(bodyStr, "name");
        string msg;
        bool ok = backend.addCategory(name, msg);
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request",
                         string("{\"ok\":") + (ok ? "true" : "false") +
                         ",\"message\":\"" + jsonEscape(msg) + "\"}");
    }

    if (req.method == "POST" && req.path == "/api/categories/remove") {
        string name = extractJsonString(bodyStr, "name");
        string msg;
        bool ok = backend.removeCategory(name, msg);
        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request",
                         string("{\"ok\":") + (ok ? "true" : "false") +
                         ",\"message\":\"" + jsonEscape(msg) + "\"}");
    }

    // ── Statistics ──────────────────────────────────────────
    if (req.method == "GET" && req.path == "/api/statistics") {
        auto stats = backend.getStatistics();
        ostringstream os;
        os << "{\"ok\":true,"
           << "\"totalFiles\":" << stats.totalFiles << ","
           << "\"totalStorageBytes\":" << stats.totalStorageBytes << ","
           << "\"mostUsedCategory\":\"" << jsonEscape(stats.mostUsedCategory) << "\","
           << "\"categoryCount\":" << stats.categoryCount << "}";
        return jsonReply(200, "OK", os.str());
    }

    // ── Change Password ─────────────────────────────────────
    if (req.method == "POST" && req.path == "/api/change-password") {
        string curPass = extractJsonString(bodyStr, "currentPassword");
        string newPass = extractJsonString(bodyStr, "newPassword");
        string msg;
        bool ok = backend.changePassword(curPass, newPass, msg);

        CryptoManager::secureClear(curPass);
        CryptoManager::secureClear(newPass);
        CryptoManager::secureClear(bodyStr);
        CryptoManager::secureClear(req.body);

        return jsonReply(ok ? 200 : 400, ok ? "OK" : "Bad Request",
                         string("{\"ok\":") + (ok ? "true" : "false") +
                         ",\"message\":\"" + jsonEscape(msg) + "\"}");
    }

    return jsonReply(404, "Not Found", "{\"ok\":false,\"message\":\"Unknown API route.\"}");
}

WebServer::HttpResponse WebServer::handleRequest(HttpRequest& req) {
    if (req.path.rfind("/api/", 0) == 0) {
        HttpResponse res = handleApiRequest(req);
        CryptoManager::secureClear(req.body);
        return res;
    }
    if (req.method == "GET") {
        return serveStaticFile(req.path);
    }
    string msg = "Method Not Allowed";
    return { 405, "Method Not Allowed", "text/plain", {}, vector<unsigned char>(msg.begin(), msg.end()) };
}

bool WebServer::start() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return false;
    }

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSock == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }

    int opt = 1;
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    // Bind strictly to 127.0.0.1 (localhost)
    bool bound = false;
    for (int candidatePort = port; candidatePort <= port + 10; candidatePort++) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<u_short>(candidatePort));
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

        if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            port = candidatePort;
            bound = true;
            break;
        }
    }

    if (!bound || listen(serverSock, 16) == SOCKET_ERROR) {
        closesocket(serverSock);
        WSACleanup();
        return false;
    }

    running = true;
    cout << "Secure Student Vault backend running at http://127.0.0.1:" << port << endl;
    cout << "Press Ctrl+C to stop the server." << endl;

    while (running) {
        SOCKET clientSock = accept(serverSock, nullptr, nullptr);
        if (clientSock == INVALID_SOCKET) {
            if (!running) break;
            continue;
        }

        HttpRequest req;
        if (readHttpRequest(static_cast<uintptr_t>(clientSock), req)) {
            HttpResponse res = handleRequest(req);
            sendHttpResponse(static_cast<uintptr_t>(clientSock), res);
            CryptoManager::secureClear(res.body);
        }
        closesocket(clientSock);
    }

    closesocket(serverSock);
    WSACleanup();
    return true;
}
