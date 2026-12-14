// ============================================================
// MetadataManager.cpp — Encrypted .meta storage (pure logic)
// ============================================================

#include "MetadataManager.h"
#include "CryptoManager.h"
#include <filesystem>
#include <fstream>

using namespace std;
namespace fs = std::filesystem;

namespace {

bool readAllBytes(const string& path, vector<unsigned char>& out) {
    ifstream inFile(path, ios::binary);
    if (!inFile.is_open()) return false;
    inFile.seekg(0, ios::end);
    streamsize sz = inFile.tellg();
    inFile.seekg(0, ios::beg);
    if (sz < 0) return false;
    out.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        inFile.read(reinterpret_cast<char*>(out.data()), sz);
    }
    inFile.close();
    return true;
}

bool writeAllBytes(const string& path, const vector<unsigned char>& data) {
    ofstream outFile(path, ios::binary | ios::trunc);
    if (!outFile.is_open()) return false;
    if (!data.empty()) {
        outFile.write(reinterpret_cast<const char*>(data.data()),
                      static_cast<streamsize>(data.size()));
    }
    outFile.close();
    return outFile.good();
}

} // namespace

MetadataManager::MetadataManager() {
    metadataPath = "";
}

MetadataManager::MetadataManager(const string& basePath) {
    metadataPath = basePath + "/data/metadata";
    fs::create_directories(metadataPath);
}

string MetadataManager::getUserMetadataDir(const string& owner) const {
    return metadataPath + "/" + owner;
}

bool MetadataManager::saveFileMetadata(const VaultFile& file,
                                       const vector<unsigned char>& key) {
    string userDir = getUserMetadataDir(file.getOwner());
    fs::create_directories(userDir);

    string plainText = file.serialize();
    vector<unsigned char> plainBytes(plainText.begin(), plainText.end());
    CryptoManager::secureClear(plainText);

    vector<unsigned char> encryptedBytes;
    bool ok = CryptoManager::encryptBytes(plainBytes, key, encryptedBytes);
    CryptoManager::secureClear(plainBytes);

    if (!ok) {
        return false;
    }

    string filePath = userDir + "/" + file.getUniqueId() + ".meta";
    return writeAllBytes(filePath, encryptedBytes);
}

vector<VaultFile> MetadataManager::loadAllMetadata(const string& owner,
                                                   const vector<unsigned char>& key) {
    vector<VaultFile> files;
    string userDir = getUserMetadataDir(owner);

    if (!fs::exists(userDir)) {
        return files;
    }

    for (const fs::directory_entry& entry : fs::directory_iterator(userDir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".meta") {
            vector<unsigned char> encryptedBytes;
            if (!readAllBytes(entry.path().string(), encryptedBytes)) {
                continue;
            }

            vector<unsigned char> plainBytes;
            if (!CryptoManager::decryptBytes(encryptedBytes, key, plainBytes)) {
                continue;
            }

            string content(plainBytes.begin(), plainBytes.end());
            CryptoManager::secureClear(plainBytes);

            VaultFile file = VaultFile::deserialize(content);
            CryptoManager::secureClear(content);

            if (file.getOwner() == owner && !file.getUniqueId().empty()) {
                files.push_back(file);
            }
        }
    }

    return files;
}

VaultFile MetadataManager::loadFileMetadata(const string& fileId,
                                            const string& owner,
                                            const vector<unsigned char>& key) {
    string filePath = getUserMetadataDir(owner) + "/" + fileId + ".meta";
    if (!fs::exists(filePath)) {
        return VaultFile();
    }

    vector<unsigned char> encryptedBytes;
    if (!readAllBytes(filePath, encryptedBytes)) {
        return VaultFile();
    }

    vector<unsigned char> plainBytes;
    if (!CryptoManager::decryptBytes(encryptedBytes, key, plainBytes)) {
        return VaultFile();
    }

    string content(plainBytes.begin(), plainBytes.end());
    CryptoManager::secureClear(plainBytes);

    VaultFile file = VaultFile::deserialize(content);
    CryptoManager::secureClear(content);

    if (file.getOwner() == owner) {
        return file;
    }
    return VaultFile();
}

void MetadataManager::deleteFileMetadata(const string& fileId, const string& owner) {
    string filePath = getUserMetadataDir(owner) + "/" + fileId + ".meta";
    if (fs::exists(filePath)) {
        fs::remove(filePath);
    }
}

bool MetadataManager::fileExists(const string& fileId, const string& owner) {
    string filePath = getUserMetadataDir(owner) + "/" + fileId + ".meta";
    return fs::exists(filePath);
}

bool MetadataManager::reEncryptAllMetadata(const string& owner,
                                           const vector<unsigned char>& oldKey,
                                           const vector<unsigned char>& newKey) {
    vector<VaultFile> files = loadAllMetadata(owner, oldKey);
    for (size_t i = 0; i < files.size(); i++) {
        if (!saveFileMetadata(files[i], newKey)) {
            return false;
        }
    }
    return true;
}
