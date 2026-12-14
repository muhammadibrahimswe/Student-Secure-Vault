#pragma once
// ================================================================
// AuthenticationManager.h — Pure logic user auth, KDF & history
//
// OOP Concept: ENCAPSULATION
// Handles registration, login verification, Argon2id key
// derivation, password changes, and encrypted activity history.
// ================================================================

#include <string>
#include <vector>
#include "User.h"
#include "CryptoManager.h"

class AuthenticationManager {
public:
    struct ActivityEntry {
        std::string action;
        std::string timestamp;
        std::string fileId;
        std::string originalName;
        std::string category;
        size_t fileSize;
    };

private:
    std::string usersPath;
    User currentUser;
    bool loggedIn;

    bool isValidUsername(const std::string& username) const;
    bool userExists(const std::string& username);
    void saveUser(const User& user);
    User loadUser(const std::string& username);
    std::string getCurrentDate();
    std::string getCurrentTimestamp();

public:
    AuthenticationManager();
    AuthenticationManager(const std::string& basePath);

    bool registerUser(const std::string& username,
                      const std::string& fullName,
                      std::string password,
                      std::string& outMessage);

    bool login(const std::string& username,
               std::string password,
               std::vector<unsigned char>& outVaultKey,
               std::string& outMessage);

    void logout();

    bool preparePasswordChange(std::string currentPassword,
                               std::string newPassword,
                               std::vector<unsigned char>& outNewKey,
                               std::string& outNewPasswordHash,
                               CryptoManager::KdfSettings& outNewSettings,
                               std::string& outMessage);

    void commitPasswordChange(const std::string& newPasswordHash,
                              const CryptoManager::KdfSettings& newSettings);

    bool isLoggedIn() const;
    User getCurrentUser() const;
    std::string getCurrentUsername() const;

    // Encrypted activity logging (stored in activity.enc)
    void logActivity(const std::string& action,
                     const std::string& fileId,
                     const std::string& originalName,
                     const std::string& vaultName,
                     const std::string& category,
                     size_t fileSize,
                     const std::vector<unsigned char>& vaultKey);

    std::vector<ActivityEntry> getActivityHistory(
        const std::vector<unsigned char>& vaultKey) const;
};
