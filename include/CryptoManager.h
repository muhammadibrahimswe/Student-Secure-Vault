#pragma once
// ================================================================
// CryptoManager.h — Central cryptographic service using libsodium
//
// OOP Concept: ENCAPSULATION & SEPARATION OF CONCERNS
// All cryptographic primitives live here so business & server code
// never mixes raw crypto operations with routing or storage logic.
// ================================================================

#include <string>
#include <vector>
#include <cstddef>
#include <sodium.h>

class CryptoManager {
public:
    // 16 KB chunk size for XChaCha20-Poly1305 secretstream
    static constexpr size_t CHUNK_SIZE = 16384;

    // 256-bit key size required by XChaCha20-Poly1305 secretstream
    static constexpr size_t KEY_BYTES = crypto_secretstream_xchacha20poly1305_KEYBYTES;

    // Non-secret Argon2id KDF parameters stored per user vault
    struct KdfSettings {
        std::string saltHex;
        unsigned long long opsLimit;
        size_t memLimit;
        int algorithm;
    };

    // --- Initialization & Secure Memory Cleanup ---
    static bool initialize();
    static void secureClear(std::string& text);
    static void secureClear(std::vector<unsigned char>& buffer);

    // --- Cryptographically Secure Random Generation ---
    static std::string generateRandomHex(size_t numBytes);

    // --- Password Hashing (for login authentication) ---
    static std::string hashPassword(const std::string& password);
    static bool verifyPassword(const std::string& password, const std::string& storedHash);

    // --- Argon2id Key Derivation (for vault encryption key) ---
    static KdfSettings createDefaultKdfSettings();
    static bool deriveKey(const std::string& password,
                          const KdfSettings& settings,
                          std::vector<unsigned char>& outKey);

    // --- XChaCha20-Poly1305 Secretstream Operations ---
    static bool encryptBytes(const std::vector<unsigned char>& plainData,
                             const std::vector<unsigned char>& key,
                             std::vector<unsigned char>& outEncrypted);

    static bool decryptBytes(const std::vector<unsigned char>& encryptedData,
                             const std::vector<unsigned char>& key,
                             std::vector<unsigned char>& outPlain);

    static bool decryptFileToDisk(const std::string& inputPath,
                                  const std::string& outputPath,
                                  const std::vector<unsigned char>& key);

    static bool decryptFileToMemory(const std::string& inputPath,
                                    const std::vector<unsigned char>& key,
                                    std::vector<unsigned char>& outPlain);

    static bool reEncryptFile(const std::string& inputPath,
                              const std::string& outputPath,
                              const std::vector<unsigned char>& oldKey,
                              const std::vector<unsigned char>& newKey);

    static bool verifyEncryptedFile(const std::string& inputPath,
                                    const std::vector<unsigned char>& key);
};
