// ============================================================
// Vault.cpp — Pure logic vault engine using libsodium & OOP
// ============================================================

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>

#include "Vault.h"
#include "FileProcessor.h"
#include "FileTypeManager.h"
#include "CryptoManager.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <ctime>
#include <cstring>

using namespace std;
namespace fs = std::filesystem;

namespace {

string toLowerCase(string text) {
    for (size_t i = 0; i < text.length(); i++) {
        text[i] = static_cast<char>(tolower(static_cast<unsigned char>(text[i])));
    }
    return text;
}

// Copies a file path to the Windows Clipboard (CF_HDROP) so the user
// can paste (Ctrl+V) the file directly into WhatsApp, Telegram, Email, etc.
bool copyFileToWindowsClipboard(const wstring& absPath) {
    if (!OpenClipboard(nullptr)) {
        return false;
    }
    EmptyClipboard();

    // DROPFILES struct followed by double-null-terminated UTF-16 file path
    size_t pathBytes = (absPath.size() + 2) * sizeof(wchar_t);
    size_t totalBytes = sizeof(DROPFILES) + pathBytes;
    HGLOBAL hMem = GlobalAlloc(GHND, totalBytes);
    if (!hMem) {
        CloseClipboard();
        return false;
    }

    DROPFILES* df = static_cast<DROPFILES*>(GlobalLock(hMem));
    if (!df) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }

    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    wchar_t* dest = reinterpret_cast<wchar_t*>(reinterpret_cast<unsigned char*>(df) + sizeof(DROPFILES));
    memcpy(dest, absPath.c_str(), absPath.size() * sizeof(wchar_t));
    dest[absPath.size()] = L'\0';
    dest[absPath.size() + 1] = L'\0';

    GlobalUnlock(hMem);

    bool ok = (SetClipboardData(CF_HDROP, hMem) != nullptr);
    if (!ok) {
        GlobalFree(hMem);
    }
    CloseClipboard();
    return ok;
}

} // namespace

Vault::Vault() {
    vaultPath = "";
    basePath = "";
    currentUser = "";
}

Vault::Vault(const string& basePath, const string& username,
             const vector<unsigned char>& derivedKey) {
    this->basePath = basePath;
    this->currentUser = username;
    this->encryptionKey = derivedKey;

    vaultPath = basePath + "/data/vault";
    fs::create_directories(vaultPath);

    metadataManager = MetadataManager(basePath);
    categoryManager = CategoryManager(basePath);
}

Vault::~Vault() {
    cleanupShareCache();
    CryptoManager::secureClear(encryptionKey);
}

string Vault::generateVaultFilename() {
    string filename;
    do {
        filename = CryptoManager::generateRandomHex(16) + ".vlt";
    } while (fs::exists(vaultPath + "/" + filename));
    return filename;
}

string Vault::generateUniqueId() {
    string id;
    do {
        id = CryptoManager::generateRandomHex(16);
    } while (metadataManager.fileExists(id, currentUser));
    return id;
}

string Vault::getCurrentDate() {
    time_t now = time(nullptr);
    struct tm timeInfo;
    localtime_s(&timeInfo, &now);

    stringstream ss;
    ss << (1900 + timeInfo.tm_year) << "-"
       << setfill('0') << setw(2) << (1 + timeInfo.tm_mon) << "-"
       << setfill('0') << setw(2) << timeInfo.tm_mday;
    return ss.str();
}

bool Vault::importBytes(const string& originalFilename,
                        const vector<unsigned char>& rawData,
                        const string& category,
                        VaultFile* outImported,
                        string& outMessage) {
    string cleanName = fs::path(originalFilename).filename().string();
    if (cleanName.empty()) {
        outMessage = "Filename cannot be empty.";
        return false;
    }

    if (!FileTypeManager::isSupported(cleanName)) {
        string ext = FileTypeManager::getExtension(cleanName);
        outMessage = "Unsupported file extension: " + (ext.empty() ? "(none)" : ext);
        return false;
    }

    string assignedCat = category.empty() ? "Personal" : category;
    string vaultFilename = generateVaultFilename();
    string vaultFilePath = vaultPath + "/" + vaultFilename;

    FileProcessor* processor = new Encryptor(encryptionKey);
    vector<unsigned char> encryptedBytes = processor->process(rawData);
    bool encryptedOk = processor->didLastOperationSucceed();
    delete processor;

    if (!encryptedOk) {
        CryptoManager::secureClear(encryptedBytes);
        outMessage = "Encryption failed.";
        return false;
    }

    ofstream outFile(vaultFilePath, ios::binary | ios::trunc);
    if (!outFile.is_open()) {
        CryptoManager::secureClear(encryptedBytes);
        outMessage = "Could not create encrypted vault file on disk.";
        return false;
    }
    if (!encryptedBytes.empty()) {
        outFile.write(reinterpret_cast<const char*>(encryptedBytes.data()),
                      static_cast<streamsize>(encryptedBytes.size()));
    }
    bool writeOk = outFile.good();
    outFile.close();
    CryptoManager::secureClear(encryptedBytes);

    if (!writeOk) {
        fs::remove(vaultFilePath);
        outMessage = "Failed writing encrypted file to disk.";
        return false;
    }

    VaultFile vaultFile(generateUniqueId(), cleanName, vaultFilename,
                        assignedCat, getCurrentDate(), currentUser, rawData.size());
    if (!metadataManager.saveFileMetadata(vaultFile, encryptionKey)) {
        fs::remove(vaultFilePath);
        outMessage = "Failed to save encrypted metadata.";
        return false;
    }

    if (outImported != nullptr) {
        *outImported = vaultFile;
    }
    outMessage = "File encrypted with XChaCha20-Poly1305 and stored securely.";
    return true;
}

bool Vault::decryptFileBytes(const string& fileId,
                             VaultFile& outInfo,
                             vector<unsigned char>& outPlainData,
                             string& outMessage) {
    CryptoManager::secureClear(outPlainData);

    outInfo = metadataManager.loadFileMetadata(fileId, currentUser, encryptionKey);
    if (outInfo.getUniqueId().empty()) {
        outMessage = "File not found or metadata authentication failed.";
        return false;
    }

    string vaultFilePath = vaultPath + "/" + outInfo.getVaultFilename();
    if (!fs::exists(vaultFilePath)) {
        outMessage = "Encrypted vault file is missing on disk.";
        return false;
    }

    Decryptor decryptor(encryptionKey);
    if (!decryptor.decryptFileToMemory(vaultFilePath, outPlainData)) {
        CryptoManager::secureClear(outPlainData);
        outMessage = "Authentication failed! File data is invalid, incomplete, or altered.";
        return false;
    }

    outMessage = "OK";
    return true;
}

// Decrypts any of the 41 file types into a temporary session cache and
// copies it to the Windows Clipboard so Ctrl+V works in any desktop app.
bool Vault::prepareSharePackage(const string& fileId,
                                VaultFile& outInfo,
                                bool& outCopiedToClipboard,
                                string& outMessage) {
    outCopiedToClipboard = false;
    outInfo = metadataManager.loadFileMetadata(fileId, currentUser, encryptionKey);
    if (outInfo.getUniqueId().empty()) {
        outMessage = "File not found or metadata authentication failed.";
        return false;
    }

    string vaultFilePath = vaultPath + "/" + outInfo.getVaultFilename();
    if (!fs::exists(vaultFilePath)) {
        outMessage = "Encrypted vault file is missing on disk.";
        return false;
    }

    string shareDir = basePath + "/data/share_cache";
    fs::create_directories(shareDir);
    fs::path sharePath = fs::absolute(fs::path(shareDir) / outInfo.getOriginalFilename());

    // Stream-decrypt via Decryptor
    Decryptor decryptor(encryptionKey);
    bool decryptedOk = decryptor.decryptFileToDisk(vaultFilePath, sharePath.string());

    if (!decryptedOk) {
        if (fs::exists(sharePath)) fs::remove(sharePath);
        outMessage = "Authentication failed! File data is invalid, incomplete, or altered.";
        return false;
    }

    outCopiedToClipboard = copyFileToWindowsClipboard(sharePath.wstring());
    outMessage = outCopiedToClipboard
        ? "File copied to clipboard! Paste (Ctrl+V) in WhatsApp, Telegram, Email, or any app."
        : "File prepared for sharing. Open share folder to drag & drop into your app.";
    return true;
}

bool Vault::revealSharedFile(const string& originalName, string& outMessage) const {
    string cleanName = fs::path(originalName).filename().string();
    if (cleanName.empty() || cleanName != originalName) {
        outMessage = "Invalid filename.";
        return false;
    }
    fs::path sharePath = fs::absolute(fs::path(basePath) / "data" / "share_cache" / cleanName);
    if (!fs::exists(sharePath)) {
        outMessage = "Share file is no longer cached. Click 'Share with App' again.";
        return false;
    }

    wstring arg = L"/select,\"" + sharePath.wstring() + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
    outMessage = "Opened Explorer with your file selected.";
    return true;
}

void Vault::cleanupShareCache() const {
    if (basePath.empty()) return;
    fs::path shareDir = fs::path(basePath) / "data" / "share_cache";
    if (fs::exists(shareDir)) {
        error_code ec;
        fs::remove_all(shareDir, ec);
    }
}

bool Vault::verifyVaultIntegrity(int& outVerifiedCount,
                                 int& outFailedCount,
                                 string& outMessage) {
    outVerifiedCount = 0;
    outFailedCount = 0;

    vector<VaultFile> files = getAllFiles();
    for (size_t i = 0; i < files.size(); i++) {
        string vaultFilePath = vaultPath + "/" + files[i].getVaultFilename();
        if (CryptoManager::verifyEncryptedFile(vaultFilePath, encryptionKey)) {
            outVerifiedCount++;
        } else {
            outFailedCount++;
        }
    }

    if (outFailedCount == 0) {
        outMessage = "Verified " + to_string(outVerifiedCount) +
                     " encrypted file(s): all XChaCha20-Poly1305 tags authentic.";
        return true;
    }
    outMessage = to_string(outFailedCount) + " file(s) failed authentication check!";
    return false;
}

bool Vault::reEncryptVaultForNewKey(const vector<unsigned char>& newKey,
                                    string& outMessage) {
    vector<VaultFile> files = getAllFiles();
    vector<pair<string, string>> oldToNewVaultPaths;

    for (size_t i = 0; i < files.size(); i++) {
        string oldPath = vaultPath + "/" + files[i].getVaultFilename();
        string tempNewPath = vaultPath + "/" + files[i].getVaultFilename() + ".reenc";

        if (!CryptoManager::reEncryptFile(oldPath, tempNewPath, encryptionKey, newKey)) {
            for (size_t j = 0; j < oldToNewVaultPaths.size(); j++) {
                if (fs::exists(oldToNewVaultPaths[j].second)) {
                    fs::remove(oldToNewVaultPaths[j].second);
                }
            }
            if (fs::exists(tempNewPath)) fs::remove(tempNewPath);
            outMessage = "Failed while re-encrypting: " + files[i].getOriginalFilename();
            return false;
        }
        oldToNewVaultPaths.push_back({ oldPath, tempNewPath });
    }

    if (!metadataManager.reEncryptAllMetadata(currentUser, encryptionKey, newKey)) {
        for (size_t j = 0; j < oldToNewVaultPaths.size(); j++) {
            if (fs::exists(oldToNewVaultPaths[j].second)) {
                fs::remove(oldToNewVaultPaths[j].second);
            }
        }
        outMessage = "Failed while re-encrypting vault metadata.";
        return false;
    }

    for (size_t i = 0; i < oldToNewVaultPaths.size(); i++) {
        fs::remove(oldToNewVaultPaths[i].first);
        fs::rename(oldToNewVaultPaths[i].second, oldToNewVaultPaths[i].first);
    }

    string actPath = basePath + "/data/users/" + currentUser + "/activity.enc";
    if (fs::exists(actPath)) {
        string actNew = actPath + ".reenc";
        if (CryptoManager::reEncryptFile(actPath, actNew, encryptionKey, newKey)) {
            fs::remove(actPath);
            fs::rename(actNew, actPath);
        } else if (fs::exists(actNew)) {
            fs::remove(actNew);
        }
    }

    CryptoManager::secureClear(encryptionKey);
    encryptionKey = newKey;
    outMessage = "Password changed and entire vault re-encrypted.";
    return true;
}

bool Vault::deleteFile(const string& fileId, string& outMessage) {
    VaultFile fileInfo = metadataManager.loadFileMetadata(fileId, currentUser, encryptionKey);
    if (fileInfo.getUniqueId().empty()) {
        outMessage = "File not found in vault.";
        return false;
    }

    string vaultFilePath = vaultPath + "/" + fileInfo.getVaultFilename();
    if (fs::exists(vaultFilePath)) {
        fs::remove(vaultFilePath);
    }
    metadataManager.deleteFileMetadata(fileId, currentUser);

    outMessage = "Deleted '" + fileInfo.getOriginalFilename() + "' permanently.";
    return true;
}

vector<VaultFile> Vault::getAllFiles() {
    return metadataManager.loadAllMetadata(currentUser, encryptionKey);
}

vector<VaultFile> Vault::searchByName(const string& name) {
    vector<VaultFile> allFiles = getAllFiles();
    vector<VaultFile> results;
    string lowerSearch = toLowerCase(name);

    for (size_t i = 0; i < allFiles.size(); i++) {
        if (toLowerCase(allFiles[i].getOriginalFilename()).find(lowerSearch) != string::npos) {
            results.push_back(allFiles[i]);
        }
    }
    return results;
}

vector<VaultFile> Vault::searchByCategory(const string& category) {
    vector<VaultFile> allFiles = getAllFiles();
    vector<VaultFile> results;
    string lowerCat = toLowerCase(category);

    for (size_t i = 0; i < allFiles.size(); i++) {
        if (toLowerCase(allFiles[i].getCategory()) == lowerCat) {
            results.push_back(allFiles[i]);
        }
    }
    return results;
}

vector<VaultFile> Vault::searchByDate(const string& date) {
    vector<VaultFile> allFiles = getAllFiles();
    vector<VaultFile> results;

    for (size_t i = 0; i < allFiles.size(); i++) {
        if (allFiles[i].getUploadDate().find(date) != string::npos) {
            results.push_back(allFiles[i]);
        }
    }
    return results;
}

size_t Vault::getTotalStorageUsed() {
    vector<VaultFile> allFiles = getAllFiles();
    size_t total = 0;
    for (size_t i = 0; i < allFiles.size(); i++) {
        total += allFiles[i].getFileSize();
    }
    return total;
}

int Vault::getTotalFiles() {
    return static_cast<int>(getAllFiles().size());
}

string Vault::getMostUsedCategory() {
    vector<VaultFile> allFiles = getAllFiles();
    if (allFiles.empty()) return "N/A";

    vector<string> catNames;
    vector<int> catCounts;

    for (size_t i = 0; i < allFiles.size(); i++) {
        string cat = allFiles[i].getCategory();
        bool found = false;
        for (size_t j = 0; j < catNames.size(); j++) {
            if (catNames[j] == cat) {
                catCounts[j]++;
                found = true;
                break;
            }
        }
        if (!found) {
            catNames.push_back(cat);
            catCounts.push_back(1);
        }
    }

    string mostUsed = catNames[0];
    int maxCount = catCounts[0];
    for (size_t i = 1; i < catNames.size(); i++) {
        if (catCounts[i] > maxCount) {
            maxCount = catCounts[i];
            mostUsed = catNames[i];
        }
    }
    return mostUsed;
}

CategoryManager& Vault::getCategoryManager() { return categoryManager; }
const vector<unsigned char>& Vault::getEncryptionKey() const { return encryptionKey; }
