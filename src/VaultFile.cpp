// ============================================================
// VaultFile.cpp — Implementation of the VaultFile class
// OOP Concept: ENCAPSULATION
// ============================================================

#include "VaultFile.h"
#include <sstream>

using namespace std;

VaultFile::VaultFile()
    : uniqueId(""), originalFilename(""), vaultFilename(""),
      category(""), uploadDate(""), owner(""), fileSize(0) {
}

VaultFile::VaultFile(const string& id, const string& origName,
                     const string& vaultName, const string& cat,
                     const string& date, const string& owner, size_t size)
    : uniqueId(id), originalFilename(origName), vaultFilename(vaultName),
      category(cat), uploadDate(date), owner(owner), fileSize(size) {
}

string VaultFile::getUniqueId() const { return uniqueId; }
string VaultFile::getOriginalFilename() const { return originalFilename; }
string VaultFile::getVaultFilename() const { return vaultFilename; }
string VaultFile::getCategory() const { return category; }
string VaultFile::getUploadDate() const { return uploadDate; }
string VaultFile::getOwner() const { return owner; }
size_t VaultFile::getFileSize() const { return fileSize; }

string VaultFile::serialize() const {
    string data = "";
    data += "ID=" + uniqueId + "\n";
    data += "ORIGINAL_NAME=" + originalFilename + "\n";
    data += "VAULT_NAME=" + vaultFilename + "\n";
    data += "CATEGORY=" + category + "\n";
    data += "UPLOAD_DATE=" + uploadDate + "\n";
    data += "OWNER=" + owner + "\n";
    data += "FILE_SIZE=" + to_string(fileSize) + "\n";
    return data;
}

VaultFile VaultFile::deserialize(const string& data) {
    string id = "", origName = "", vaultName = "";
    string cat = "", date = "", owner = "";
    size_t size = 0;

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
            if (key == "ID")                 id        = value;
            else if (key == "ORIGINAL_NAME") origName  = value;
            else if (key == "VAULT_NAME")    vaultName = value;
            else if (key == "CATEGORY")      cat       = value;
            else if (key == "UPLOAD_DATE")   date      = value;
            else if (key == "OWNER")         owner     = value;
            else if (key == "FILE_SIZE")     size      = static_cast<size_t>(stoull(value));
        } catch (...) {
            // Ignore malformed numeric values safely
        }
    }

    return VaultFile(id, origName, vaultName, cat, date, owner, size);
}
