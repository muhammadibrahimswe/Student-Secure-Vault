#pragma once
// ================================================================
// WebServer.h — Minimal localhost HTTP server for the Web UI
//
// OOP Concept: ENCAPSULATION & SEPARATION OF CONCERNS
// Serves the separate HTML/CSS/JS frontend from ./frontend and
// bridges HTTP requests to the pure-logic SecureStudentVault
// backend. Zero console UI formatting exists in backend classes.
// ================================================================

#include <string>
#include <vector>
#include <map>
#include "SecureStudentVault.h"

class WebServer {
private:
    SecureStudentVault& backend;
    std::string frontendDir;
    int port;
    bool running;

    struct HttpRequest {
        std::string method;
        std::string path;
        std::string query;
        std::map<std::string, std::string> headers;
        std::vector<unsigned char> body;
    };

    struct HttpResponse {
        int statusCode;
        std::string statusText;
        std::string contentType;
        std::vector<std::string> extraHeaders;
        std::vector<unsigned char> body;
    };

    bool readHttpRequest(uintptr_t clientSocket, HttpRequest& outReq);
    void sendHttpResponse(uintptr_t clientSocket, const HttpResponse& res);
    HttpResponse handleRequest(HttpRequest& req);
    HttpResponse serveStaticFile(const std::string& urlPath);
    HttpResponse handleApiRequest(HttpRequest& req);

public:
    WebServer(SecureStudentVault& backendRef,
              const std::string& frontendPath = "./frontend",
              int listenPort = 8080);

    bool start();
    int getPort() const;
};
