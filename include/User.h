#pragma once
// ================================================================
// User.h — Represents a registered user of the vault
//
// OOP Concept: ENCAPSULATION
// Stores account credentials (Argon2id password hash) and the
// non-secret Argon2id KDF parameters (salt, opsLimit, memLimit)
// needed to re-derive the vault encryption key at login.
// Never stores the plaintext password or derived encryption key.
// ================================================================

#include <string>
#include "CryptoManager.h"

class User {
private:
    std::string username;                  // Unique login name
    std::string passwordHash;              // Argon2id login verification hash
    std::string fullName;                  // Display name of the user
    std::string registrationDate;          // Account creation date (YYYY-MM-DD)
    CryptoManager::KdfSettings kdfSettings;// Salt + Argon2id settings (not secret)

public:
    User();
    User(const std::string& username, const std::string& passwordHash,
         const std::string& fullName, const std::string& regDate,
         const CryptoManager::KdfSettings& kdfSettings);

    // --- Getters ---
    std::string getUsername() const;
    std::string getPasswordHash() const;
    std::string getFullName() const;
    std::string getRegistrationDate() const;
    CryptoManager::KdfSettings getKdfSettings() const;

    // --- Setters ---
    void setPasswordHash(const std::string& hash);
    void setKdfSettings(const CryptoManager::KdfSettings& settings);

    // --- Serialization ---
    std::string serialize() const;
    static User deserialize(const std::string& data);
};
