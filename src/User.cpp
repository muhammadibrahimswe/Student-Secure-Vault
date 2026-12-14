// ============================================================
// User.cpp — Implementation of the User class
// OOP Concept: ENCAPSULATION
// ============================================================

#include "User.h"
#include <sstream>

using namespace std;

User::User()
    : username(""), passwordHash(""), fullName(""), registrationDate("") {
    kdfSettings.saltHex = "";
    kdfSettings.opsLimit = 0;
    kdfSettings.memLimit = 0;
    kdfSettings.algorithm = 0;
}

User::User(const string& username, const string& passwordHash,
           const string& fullName, const string& regDate,
           const CryptoManager::KdfSettings& kdfSettings)
    : username(username), passwordHash(passwordHash),
      fullName(fullName), registrationDate(regDate),
      kdfSettings(kdfSettings) {
}

string User::getUsername() const {
    return username;
}

string User::getPasswordHash() const {
    return passwordHash;
}

string User::getFullName() const {
    return fullName;
}

string User::getRegistrationDate() const {
    return registrationDate;
}

CryptoManager::KdfSettings User::getKdfSettings() const {
    return kdfSettings;
}

void User::setPasswordHash(const string& hash) {
    passwordHash = hash;
}

void User::setKdfSettings(const CryptoManager::KdfSettings& settings) {
    kdfSettings = settings;
}

string User::serialize() const {
    string data = "";
    data += "USERNAME=" + username + "\n";
    data += "PASSWORD_HASH=" + passwordHash + "\n";
    data += "FULL_NAME=" + fullName + "\n";
    data += "REG_DATE=" + registrationDate + "\n";
    data += "VAULT_SALT=" + kdfSettings.saltHex + "\n";
    data += "KDF_OPSLIMIT=" + to_string(kdfSettings.opsLimit) + "\n";
    data += "KDF_MEMLIMIT=" + to_string(kdfSettings.memLimit) + "\n";
    data += "KDF_ALG=" + to_string(kdfSettings.algorithm) + "\n";
    return data;
}

User User::deserialize(const string& data) {
    string username = "", passwordHash = "", fullName = "", regDate = "";
    CryptoManager::KdfSettings kdf{};

    istringstream stream(data);
    string line;

    while (getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        size_t pos = line.find('=');
        if (pos == string::npos) continue;

        string key   = line.substr(0, pos);
        string value = line.substr(pos + 1);

        try {
            if (key == "USERNAME")           username      = value;
            else if (key == "PASSWORD_HASH") passwordHash  = value;
            else if (key == "FULL_NAME")     fullName      = value;
            else if (key == "REG_DATE")      regDate       = value;
            else if (key == "VAULT_SALT")    kdf.saltHex   = value;
            else if (key == "KDF_OPSLIMIT")  kdf.opsLimit  = stoull(value);
            else if (key == "KDF_MEMLIMIT")  kdf.memLimit  = static_cast<size_t>(stoull(value));
            else if (key == "KDF_ALG")       kdf.algorithm = stoi(value);
        } catch (...) {
            // Ignore malformed numeric lines safely
        }
    }

    return User(username, passwordHash, fullName, regDate, kdf);
}
