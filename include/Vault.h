#pragma once
// ================================================================
// Vault.h — Pure logic vault engine
//
// OOP Concept: COMPOSITION (HAS-A relationship)
// Owns MetadataManager and CategoryManager, and holds the
// Argon2id-derived key in memory only while logged in.
// ================================================================

#include <string>
#include <vector>
#include "VaultFile.h"
#include "MetadataManager.h"
#include "CategoryManager.h"

class Vault {
private:
    std::string vaultPath;
    std::string basePath;
    std::string currentUser;
    std::vector<unsigned char> encryptionKey;

    MetadataManager metadataManager;
    CategoryManager categoryManager;

    std::string generateVaultFilename();
    std::string generateUniqueId();
    std::string getCurrentDate();

public:
    Vault();
    Vault(const std::string& basePath, const std::string& username,
          const std::vector<unsigned char>& derivedKey);
    ~Vault();

    // --- Core vault operations ---
    bool importBytes(const std::string& originalFilename,
                     const std::vector<unsigned char>& rawData,
                     const std::string& category,
                     VaultFile* outImported,
                     std::string& outMessage);

    bool decryptFileBytes(const std::string& fileId,
                          VaultFile& outInfo,
                          std::vector<unsigned char>& outPlainData,
                          std::string& outMessage);

    bool prepareSharePackage(const std::string& fileId,
                             VaultFile& outInfo,
                             bool& outCopiedToClipboard,
                             std::string& outMessage);

    bool revealSharedFile(const std::string& originalName,
                          std::string& outMessage) const;

    void cleanupShareCache() const;

    bool verifyVaultIntegrity(int& outVerifiedCount,
                              int& outFailedCount,
                              std::string& outMessage);

    bool deleteFile(const std::string& fileId, std::string& outMessage);

    bool reEncryptVaultForNewKey(const std::vector<unsigned char>& newKey,
                                 std::string& outMessage);

    // --- Search & retrieval ---
    std::vector<VaultFile> getAllFiles();
    std::vector<VaultFile> searchByName(const std::string& name);
    std::vector<VaultFile> searchByCategory(const std::string& category);
    std::vector<VaultFile> searchByDate(const std::string& date);

    // --- Accessors ---
    CategoryManager& getCategoryManager();
    const std::vector<unsigned char>& getEncryptionKey() const;
    size_t getTotalStorageUsed();
    int getTotalFiles();
    std::string getMostUsedCategory();
};
