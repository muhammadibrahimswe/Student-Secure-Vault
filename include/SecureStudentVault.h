#pragma once
// ================================================================
// SecureStudentVault.h — Pure backend application controller
// ================================================================

#include <string>
#include <vector>
#include "AuthenticationManager.h"
#include "Vault.h"
#include "StatisticsManager.h"
#include "FilePreviewService.h"

class SecureStudentVault {
private:
    std::string basePath;
    AuthenticationManager authManager;
    Vault* vault;

    void initializeDirectories();

public:
    SecureStudentVault(const std::string& basePath = ".");
    ~SecureStudentVault();

    // --- Session & Auth ---
    bool registerUser(const std::string& username,
                      const std::string& fullName,
                      const std::string& password,
                      std::string& outMessage);
    bool login(const std::string& username,
               const std::string& password,
               std::string& outMessage);
    void logout();
    bool isLoggedIn() const;
    User getCurrentUser() const;
    bool changePassword(const std::string& currentPassword,
                        const std::string& newPassword,
                        std::string& outMessage);

    // --- Vault Operations ---
    std::vector<VaultFile> getAllFiles();
    std::vector<VaultFile> searchFiles(const std::string& by, const std::string& query);

    bool importUploadedFile(const std::string& filename,
                            const std::vector<unsigned char>& rawData,
                            const std::string& category,
                            VaultFile& outImported,
                            std::string& outMessage);

    bool previewFile(const std::string& fileId,
                     VaultFile& outInfo,
                     FilePreviewService::PreviewData& outPreview,
                     std::string& outMessage);

    bool getDecryptedBytes(const std::string& fileId,
                           bool logAsExport,
                           VaultFile& outInfo,
                           std::vector<unsigned char>& outPlainData,
                           std::string& outMessage);

    bool shareFileWithApp(const std::string& fileId,
                          VaultFile& outInfo,
                          bool& outCopiedToClipboard,
                          std::string& outMessage);

    bool revealSharedFile(const std::string& originalName,
                          std::string& outMessage);

    bool verifyIntegrity(int& outVerifiedCount,
                         int& outFailedCount,
                         std::string& outMessage);

    bool deleteFile(const std::string& fileId, std::string& outMessage);

    // --- History ---
    std::vector<AuthenticationManager::ActivityEntry> getHistory();

    // --- Categories & Stats ---
    std::vector<std::string> getCategories();
    bool addCategory(const std::string& name, std::string& outMessage);
    bool removeCategory(const std::string& name, std::string& outMessage);
    StatisticsManager::VaultStats getStatistics();
};
