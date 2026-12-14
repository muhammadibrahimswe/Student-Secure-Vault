#pragma once
// ================================================================
// VaultFile.h — Represents metadata of a file stored in the vault
//
// OOP Concept: ENCAPSULATION
// Every piece of information about an encrypted file (original
// name, vault name, category, size, etc.) is kept private.
// Public getters provide safe, read-only access.
// ================================================================

#include <string>
#include <cstddef>   // for size_t

class VaultFile {
private:
    // --- Encapsulated metadata fields ---
    std::string uniqueId;           // Unique identifier (timestamp + random)
    std::string originalFilename;   // Original name before encryption
    std::string vaultFilename;      // Randomized .vlt filename in vault
    std::string category;           // User-assigned category (e.g. "Academic")
    std::string uploadDate;         // Date the file was imported (YYYY-MM-DD)
    std::string owner;              // Username who owns this file
    size_t fileSize;                // Size in bytes of the original file

public:
    // --- Constructors ---
    VaultFile();  // Default: empty metadata
    VaultFile(const std::string& id, const std::string& origName,
              const std::string& vaultName, const std::string& cat,
              const std::string& date, const std::string& owner, size_t size);

    // --- Getters (Encapsulation: controlled read access) ---
    std::string getUniqueId() const;
    std::string getOriginalFilename() const;
    std::string getVaultFilename() const;
    std::string getCategory() const;
    std::string getUploadDate() const;
    std::string getOwner() const;
    size_t getFileSize() const;

    // --- Serialization (File Handling: save/load from disk) ---
    std::string serialize() const;
    static VaultFile deserialize(const std::string& data);
};
