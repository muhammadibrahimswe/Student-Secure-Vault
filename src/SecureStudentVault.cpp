// ============================================================
// SecureStudentVault.cpp — Pure backend controller (no UI code)
// ============================================================

#include "SecureStudentVault.h"
#include "CryptoManager.h"
#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

SecureStudentVault::SecureStudentVault(const string& basePath)
    : basePath(basePath), authManager(basePath), vault(nullptr) {
    initializeDirectories();
}

SecureStudentVault::~SecureStudentVault() {
    if (vault != nullptr) {
        delete vault;
        vault = nullptr;
    }
}

void SecureStudentVault::initializeDirectories() {
    fs::create_directories(basePath + "/data/users");
    fs::create_directories(basePath + "/data/vault");
    fs::create_directories(basePath + "/data/metadata");
    fs::create_directories(basePath + "/data/categories");
}

bool SecureStudentVault::registerUser(const string& username,
                                        const string& fullName,
                                        const string& password,
                                        string& outMessage) {
    return authManager.registerUser(username, fullName, password, outMessage);
}

bool SecureStudentVault::login(const string& username,
                                 const string& password,
                                 string& outMessage) {
    if (vault != nullptr) {
        delete vault;
        vault = nullptr;
    }

    vector<unsigned char> derivedKey;
    if (!authManager.login(username, password, derivedKey, outMessage)) {
        CryptoManager::secureClear(derivedKey);
        return false;
    }

    vault = new Vault(basePath, authManager.getCurrentUsername(), derivedKey);
    CryptoManager::secureClear(derivedKey);
    return true;
}

void SecureStudentVault::logout() {
    if (vault != nullptr) {
        delete vault;
        vault = nullptr;
    }
    authManager.logout();
}

bool SecureStudentVault::isLoggedIn() const {
    return authManager.isLoggedIn() && vault != nullptr;
}

User SecureStudentVault::getCurrentUser() const {
    return authManager.getCurrentUser();
}

bool SecureStudentVault::changePassword(const string& currentPassword,
                                          const string& newPassword,
                                          string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }

    vector<unsigned char> newKey;
    string newHash;
    CryptoManager::KdfSettings newSettings;

    if (!authManager.preparePasswordChange(currentPassword, newPassword,
                                           newKey, newHash, newSettings, outMessage)) {
        CryptoManager::secureClear(newKey);
        return false;
    }

    bool ok = vault->reEncryptVaultForNewKey(newKey, outMessage);
    if (ok) {
        authManager.commitPasswordChange(newHash, newSettings);
        authManager.logActivity("PASSWORD_CHANGED", "", "-", "-", "-", 0,
                                vault->getEncryptionKey());
    }

    CryptoManager::secureClear(newKey);
    CryptoManager::secureClear(newHash);
    return ok;
}

vector<VaultFile> SecureStudentVault::getAllFiles() {
    if (!isLoggedIn()) return {};
    return vault->getAllFiles();
}

vector<VaultFile> SecureStudentVault::searchFiles(const string& by, const string& query) {
    if (!isLoggedIn()) return {};
    if (query.empty()) return vault->getAllFiles();
    if (by == "category") return vault->searchByCategory(query);
    if (by == "date") return vault->searchByDate(query);
    return vault->searchByName(query);
}

bool SecureStudentVault::importUploadedFile(const string& filename,
                                              const vector<unsigned char>& rawData,
                                              const string& category,
                                              VaultFile& outImported,
                                              string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    if (vault->importBytes(filename, rawData, category, &outImported, outMessage)) {
        authManager.logActivity("ENCRYPTED",
                                outImported.getUniqueId(),
                                outImported.getOriginalFilename(),
                                outImported.getVaultFilename(),
                                outImported.getCategory(),
                                outImported.getFileSize(),
                                vault->getEncryptionKey());
        return true;
    }
    return false;
}

bool SecureStudentVault::previewFile(const string& fileId,
                                       VaultFile& outInfo,
                                       FilePreviewService::PreviewData& outPreview,
                                       string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }

    vector<unsigned char> plainData;
    if (!vault->decryptFileBytes(fileId, outInfo, plainData, outMessage)) {
        CryptoManager::secureClear(plainData);
        return false;
    }

    outPreview = FilePreviewService::buildPreview(outInfo.getOriginalFilename(), plainData);
    CryptoManager::secureClear(plainData);

    authManager.logActivity("DECRYPTED",
                            outInfo.getUniqueId(),
                            outInfo.getOriginalFilename(),
                            outInfo.getVaultFilename(),
                            outInfo.getCategory(),
                            outInfo.getFileSize(),
                            vault->getEncryptionKey());
    return true;
}

bool SecureStudentVault::getDecryptedBytes(const string& fileId,
                                             bool logAsExport,
                                             VaultFile& outInfo,
                                             vector<unsigned char>& outPlainData,
                                             string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    if (!vault->decryptFileBytes(fileId, outInfo, outPlainData, outMessage)) {
        return false;
    }
    if (logAsExport) {
        authManager.logActivity("EXPORTED",
                                outInfo.getUniqueId(),
                                outInfo.getOriginalFilename(),
                                outInfo.getVaultFilename(),
                                outInfo.getCategory(),
                                outInfo.getFileSize(),
                                vault->getEncryptionKey());
    }
    return true;
}

bool SecureStudentVault::shareFileWithApp(const string& fileId,
                                            VaultFile& outInfo,
                                            bool& outCopiedToClipboard,
                                            string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    if (vault->prepareSharePackage(fileId, outInfo, outCopiedToClipboard, outMessage)) {
        authManager.logActivity("SHARED",
                                outInfo.getUniqueId(),
                                outInfo.getOriginalFilename(),
                                outInfo.getVaultFilename(),
                                outInfo.getCategory(),
                                outInfo.getFileSize(),
                                vault->getEncryptionKey());
        return true;
    }
    return false;
}

bool SecureStudentVault::revealSharedFile(const string& originalName, string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    return vault->revealSharedFile(originalName, outMessage);
}

bool SecureStudentVault::verifyIntegrity(int& outVerifiedCount,
                                           int& outFailedCount,
                                           string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    return vault->verifyVaultIntegrity(outVerifiedCount, outFailedCount, outMessage);
}

bool SecureStudentVault::deleteFile(const string& fileId, string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    VaultFile info;
    vector<VaultFile> all = vault->getAllFiles();
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i].getUniqueId() == fileId) { info = all[i]; break; }
    }

    if (vault->deleteFile(fileId, outMessage)) {
        if (!info.getUniqueId().empty()) {
            authManager.logActivity("DELETED",
                                    info.getUniqueId(),
                                    info.getOriginalFilename(),
                                    info.getVaultFilename(),
                                    info.getCategory(),
                                    info.getFileSize(),
                                    vault->getEncryptionKey());
        }
        return true;
    }
    return false;
}

vector<AuthenticationManager::ActivityEntry> SecureStudentVault::getHistory() {
    if (!isLoggedIn()) return {};
    return authManager.getActivityHistory(vault->getEncryptionKey());
}

vector<string> SecureStudentVault::getCategories() {
    if (!isLoggedIn()) return {};
    return vault->getCategoryManager().getAllCategories();
}

bool SecureStudentVault::addCategory(const string& name, string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    return vault->getCategoryManager().addCategory(name, outMessage);
}

bool SecureStudentVault::removeCategory(const string& name, string& outMessage) {
    if (!isLoggedIn()) {
        outMessage = "Not logged in.";
        return false;
    }
    return vault->getCategoryManager().removeCategory(name, outMessage);
}

StatisticsManager::VaultStats SecureStudentVault::getStatistics() {
    if (!isLoggedIn()) return { 0, 0, "N/A", 0 };
    return StatisticsManager::computeStatistics(*vault);
}
