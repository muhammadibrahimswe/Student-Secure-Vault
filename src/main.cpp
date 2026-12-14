// ================================================================
// main.cpp — Entry Point for Secure Student Vault Backend
//
// Initializes libsodium, creates the pure-logic backend, opens
// the web frontend in the browser, and starts the local server.
// ================================================================

#include "SecureStudentVault.h"
#include "CryptoManager.h"
#include "WebServer.h"

#include <windows.h>
#include <shellapi.h>
#include <iostream>
#include <string>

using namespace std;

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);

    if (!CryptoManager::initialize()) {
        cerr << "Fatal: Could not initialize libsodium." << endl;
        return 1;
    }

    int port = 8080;
    bool openBrowser = true;
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--no-open") {
            openBrowser = false;
        } else if (arg.rfind("--port=", 0) == 0) {
            try { port = stoi(arg.substr(7)); } catch (...) {}
        }
    }

    try {
        SecureStudentVault backend(".");
        WebServer server(backend, "./frontend", port);

        if (openBrowser) {
            string url = "http://127.0.0.1:" + to_string(server.getPort());
            ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }

        if (!server.start()) {
            cerr << "Fatal: Failed to start local web server." << endl;
            return 1;
        }
    } catch (const exception& e) {
        cerr << "Fatal error: " << e.what() << endl;
        return 1;
    }

    return 0;
}
