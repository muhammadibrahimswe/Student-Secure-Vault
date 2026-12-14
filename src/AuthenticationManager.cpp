// ============================================================
// AuthenticationManager.cpp — Pure logic auth, Argon2id & history
// ============================================================

#include "AuthenticationManager.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cctype>

using namespace std;
namespace fs = std::filesystem;

AuthenticationManager::AuthenticationManager()
    : usersPath(""), loggedIn(false) {
}

AuthenticationManager::AuthenticationManager(const string& basePath)
    : usersPath(basePath + "/data/users"), loggedIn(false) {
    fs::create_directories(usersPath);
}

bool AuthenticationManager::isValidUsername(const string& username) const {
    if (username.empty() || username.size() > 32) {
        return false;
    }
    for (size_t i = 0; i < username.size(); i++) {
        unsigned char c = static_cast<unsigned char>(username[i]);
        if (!isalnum(c) && c != '_' && c != '-') {
            return false;
        }
    }
    return true;
}

string AuthenticationManager::getCurrentDate() {
    time_t now = time(nullptr);
    struct tm timeInfo;
    localtime_s(&timeInfo, &now);

    stringstream ss;
    ss << (1900 + timeInfo.tm_year) << "-"
       << setfill('0') << setw(2) << (1 + timeInfo.tm_mon) << "-"
       << setfill('0') << setw(2) << timeInfo.tm_mday;
    return ss.str();
}

string AuthenticationManager::getCurrentTimestamp() {
    time_t now = time(nullptr);
    struct tm timeInfo;
    localtime_s(&timeInfo, &now);

    stringstream ss;
    ss << (1900 + timeInfo.tm_year) << "-"
       << setfill('0') << setw(2) << (1 + timeInfo.tm_mon) << "-"
       << setfill('0') << setw(2) << timeInfo.tm_mday << " "
       << setfill('0') << setw(2) << timeInfo.tm_hour << ":"
       << setfill('0') << setw(2) << timeInfo.tm_min << ":"
       << setfill('0') << setw(2) << timeInfo.tm_sec;
    return ss.str();
}

bool AuthenticationManager::userExists(const string& username) {
    string credPath = usersPath + "/" + username + "/credentials.usr";
    return fs::exists(credPath);
}

void AuthenticationManager::saveUser(const User& user) {
    string userFolder = usersPath + "/" + user.getUsername();
    fs::create_directories(userFolder);

    string credPath = userFolder + "/credentials.usr";
    ofstream credFile(credPath, ios::trunc);
    if (credFile.is_open()) {
        credFile << user.serialize();
        credFile.close();
    }
}

User AuthenticationManager::loadUser(const string& username) {
    string credPath = usersPath + "/" + username + "/credentials.usr";
    ifstream inFile(credPath);
    if (inFile.is_open()) {
        string content = "";
        string line;
        while (getline(inFile, line)) {
            content += line + "\n";
        }
        inFile.close();
        return User::deserialize(content);
    }
    return User();
}

bool AuthenticationManager::registerUser(const string& username,
                                         const string& fullName,
                                         string password,
                                         string& outMessage) {
    if (!isValidUsername(username)) {
        CryptoManager::secureClear(password);
        outMessage = "Username must be 1-32 characters (letters, digits, '_' or '-').";
        return false;
    }

    if (userExists(username)) {
        CryptoManager::secureClear(password);
        outMessage = "Username '" + username + "' already exists.";
        return false;
    }

    if (fullName.empty()) {
        CryptoManager::secureClear(password);
        outMessage = "Full name cannot be empty.";
        return false;
    }

    if (password.size() < 6) {
        CryptoManager::secureClear(password);
        outMessage = "Password must be at least 6 characters.";
        return false;
    }

    CryptoManager::KdfSettings kdfSettings = CryptoManager::createDefaultKdfSettings();
    string hashedPass = CryptoManager::hashPassword(password);
    CryptoManager::secureClear(password);

    if (hashedPass.empty()) {
        outMessage = "Failed to hash password with Argon2id.";
        return false;
    }

    User newUser(username, hashedPass, fullName, getCurrentDate(), kdfSettings);
    saveUser(newUser);

    outMessage = "Account created successfully! Welcome, " + fullName + ".";
    return true;
}

bool AuthenticationManager::login(const string& username,
                                  string password,
                                  vector<unsigned char>& outVaultKey,
                                  string& outMessage) {
    CryptoManager::secureClear(outVaultKey);

    if (!isValidUsername(username) || !userExists(username)) {
        CryptoManager::secureClear(password);
        outMessage = "Invalid username or password.";
        return false;
    }

    User user = loadUser(username);

    if (user.getKdfSettings().saltHex.empty() ||
        user.getPasswordHash().rfind("$argon2id$", 0) != 0) {
        CryptoManager::secureClear(password);
        outMessage = "Account uses legacy v1.0 format. Please register a new Argon2id account.";
        return false;
    }

    if (!CryptoManager::verifyPassword(password, user.getPasswordHash())) {
        CryptoManager::secureClear(password);
        outMessage = "Invalid username or password.";
        return false;
    }

    bool keyOk = CryptoManager::deriveKey(password, user.getKdfSettings(), outVaultKey);
    CryptoManager::secureClear(password);

    if (!keyOk) {
        outMessage = "Failed to derive vault encryption key.";
        return false;
    }

    currentUser = user;
    loggedIn = true;

    logActivity("LOGIN", "", "-", "-", "-", 0, outVaultKey);
    outMessage = "Welcome back, " + user.getFullName() + ".";
    return true;
}

void AuthenticationManager::logout() {
    currentUser = User();
    loggedIn = false;
}

bool AuthenticationManager::preparePasswordChange(
    string currentPassword,
    string newPassword,
    vector<unsigned char>& outNewKey,
    string& outNewPasswordHash,
    CryptoManager::KdfSettings& outNewSettings,
    string& outMessage) {

    CryptoManager::secureClear(outNewKey);
    if (!loggedIn) {
        CryptoManager::secureClear(currentPassword);
        CryptoManager::secureClear(newPassword);
        outMessage = "Not logged in.";
        return false;
    }

    if (!CryptoManager::verifyPassword(currentPassword, currentUser.getPasswordHash())) {
        CryptoManager::secureClear(currentPassword);
        CryptoManager::secureClear(newPassword);
        outMessage = "Current password is incorrect.";
        return false;
    }
    CryptoManager::secureClear(currentPassword);

    if (newPassword.size() < 6) {
        CryptoManager::secureClear(newPassword);
        outMessage = "New password must be at least 6 characters.";
        return false;
    }

    outNewSettings = CryptoManager::createDefaultKdfSettings();
    outNewPasswordHash = CryptoManager::hashPassword(newPassword);
    bool keyOk = CryptoManager::deriveKey(newPassword, outNewSettings, outNewKey);
    CryptoManager::secureClear(newPassword);

    if (!keyOk || outNewPasswordHash.empty()) {
        CryptoManager::secureClear(outNewKey);
        outMessage = "Failed to derive new encryption key.";
        return false;
    }

    outMessage = "New key derived.";
    return true;
}

void AuthenticationManager::commitPasswordChange(
    const string& newPasswordHash,
    const CryptoManager::KdfSettings& newSettings) {
    currentUser.setPasswordHash(newPasswordHash);
    currentUser.setKdfSettings(newSettings);
    saveUser(currentUser);
}

bool AuthenticationManager::isLoggedIn() const { return loggedIn; }
User AuthenticationManager::getCurrentUser() const { return currentUser; }
string AuthenticationManager::getCurrentUsername() const { return currentUser.getUsername(); }

void AuthenticationManager::logActivity(const string& action,
                                        const string& fileId,
                                        const string& originalName,
                                        const string& vaultName,
                                        const string& category,
                                        size_t fileSize,
                                        const vector<unsigned char>& vaultKey) {
    if (!loggedIn || vaultKey.size() != CryptoManager::KEY_BYTES) {
        return;
    }

    string logPath = usersPath + "/" + currentUser.getUsername() + "/activity.enc";
    string existingLog;

    if (fs::exists(logPath)) {
        vector<unsigned char> plainBytes;
        if (CryptoManager::decryptFileToMemory(logPath, vaultKey, plainBytes)) {
            existingLog.assign(plainBytes.begin(), plainBytes.end());
            CryptoManager::secureClear(plainBytes);
        }
    }

    stringstream entry;
    entry << "---\n";
    entry << "ACTION=" << action << "\n";
    entry << "TIMESTAMP=" << getCurrentTimestamp() << "\n";
    if (!fileId.empty()) {
        entry << "FILE_ID=" << fileId << "\n";
    }
    if (originalName != "-") {
        entry << "ORIGINAL_NAME=" << originalName << "\n";
        entry << "VAULT_NAME=" << vaultName << "\n";
        entry << "CATEGORY=" << category << "\n";
        entry << "FILE_SIZE=" << fileSize << "\n";
    }

    existingLog += entry.str();

    vector<unsigned char> plainOut(existingLog.begin(), existingLog.end());
    CryptoManager::secureClear(existingLog);

    vector<unsigned char> encOut;
    if (CryptoManager::encryptBytes(plainOut, vaultKey, encOut)) {
        ofstream outFile(logPath, ios::binary | ios::trunc);
        if (outFile.is_open()) {
            outFile.write(reinterpret_cast<const char*>(encOut.data()),
                          static_cast<streamsize>(encOut.size()));
            outFile.close();
        }
    }
    CryptoManager::secureClear(plainOut);
    CryptoManager::secureClear(encOut);
}

vector<AuthenticationManager::ActivityEntry> AuthenticationManager::getActivityHistory(
    const vector<unsigned char>& vaultKey) const {
    vector<ActivityEntry> entries;
    if (!loggedIn || vaultKey.size() != CryptoManager::KEY_BYTES) {
        return entries;
    }

    string logPath = usersPath + "/" + currentUser.getUsername() + "/activity.enc";
    if (!fs::exists(logPath)) {
        return entries;
    }

    vector<unsigned char> plainBytes;
    if (!CryptoManager::decryptFileToMemory(logPath, vaultKey, plainBytes)) {
        CryptoManager::secureClear(plainBytes);
        return entries;
    }

    string text(plainBytes.begin(), plainBytes.end());
    CryptoManager::secureClear(plainBytes);

    istringstream stream(text);
    CryptoManager::secureClear(text);

    string line;
    ActivityEntry current{};
    bool hasData = false;

    auto flushCurrent = [&]() {
        if (hasData && !current.originalName.empty() &&
            (current.action == "DECRYPTED" ||
             current.action == "EXPORTED" ||
             current.action == "SHARED")) {
            entries.push_back(current);
        }
        current = ActivityEntry{};
        hasData = false;
    };

    while (getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "---") {
            flushCurrent();
            continue;
        }
        size_t pos = line.find('=');
        if (pos == string::npos) continue;
        hasData = true;
        string key = line.substr(0, pos);
        string value = line.substr(pos + 1);

        if (key == "ACTION") current.action = value;
        else if (key == "TIMESTAMP") current.timestamp = value;
        else if (key == "FILE_ID") current.fileId = value;
        else if (key == "ORIGINAL_NAME") current.originalName = value;
        else if (key == "CATEGORY") current.category = value;
        else if (key == "FILE_SIZE") {
            try { current.fileSize = static_cast<size_t>(stoull(value)); }
            catch (...) { current.fileSize = 0; }
        }
    }
    flushCurrent();

    // Newest entries first
    reverse(entries.begin(), entries.end());
    return entries;
}
