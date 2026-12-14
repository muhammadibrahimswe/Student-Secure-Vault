#pragma once
// ================================================================
// MetadataManager.h — Manages encrypted .meta records on disk
//
// OOP Concepts: ENCAPSULATION + FILE HANDLING
// Pure backend persistence class. Every .meta record is encrypted
// with XChaCha20-Poly1305 secretstream so original filenames and
// details are never left readable on disk.
// ================================================================

#include <string>
#include <vector>
#include "VaultFile.h"

class MetadataManager {
private:
    std::string metadataPath;

    std::string getUserMetadataDir(const std::string& owner) const;

public:
    MetadataManager();
    MetadataManager(const std::string& basePath);

    bool saveFileMetadata(const VaultFile& file,
                          const std::vector<unsigned char>& key);

    std::vector<VaultFile> loadAllMetadata(const std::string& owner,
                                           const std::vector<unsigned char>& key);

    VaultFile loadFileMetadata(const std::string& fileId,
                               const std::string& owner,
                               const std::vector<unsigned char>& key);

    void deleteFileMetadata(const std::string& fileId, const std::string& owner);

    bool fileExists(const std::string& fileId, const std::string& owner);

    bool reEncryptAllMetadata(const std::string& owner,
                              const std::vector<unsigned char>& oldKey,
                              const std::vector<unsigned char>& newKey);
};
