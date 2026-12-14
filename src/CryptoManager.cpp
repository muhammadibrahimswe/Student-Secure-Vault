// ============================================================
// CryptoManager.cpp — libsodium cryptographic implementation
// ============================================================

#include "CryptoManager.h"
#include <fstream>
#include <filesystem>
#include <algorithm>

using namespace std;
namespace fs = std::filesystem;

namespace {

string bytesToHex(const vector<unsigned char>& bytes) {
    if (bytes.empty()) return "";
    vector<char> hexBuf(bytes.size() * 2 + 1);
    sodium_bin2hex(hexBuf.data(), hexBuf.size(), bytes.data(), bytes.size());
    return string(hexBuf.data());
}

bool hexToBytes(const string& hex, vector<unsigned char>& outBytes) {
    if (hex.empty() || (hex.size() % 2 != 0)) {
        return false;
    }
    outBytes.resize(hex.size() / 2);
    size_t binLen = 0;
    if (sodium_hex2bin(outBytes.data(), outBytes.size(),
                       hex.c_str(), hex.size(),
                       nullptr, &binLen, nullptr) != 0) {
        outBytes.clear();
        return false;
    }
    outBytes.resize(binLen);
    return true;
}

} // namespace

bool CryptoManager::initialize() {
    return sodium_init() >= 0;
}

void CryptoManager::secureClear(string& text) {
    if (!text.empty()) {
        sodium_memzero(&text[0], text.size());
        text.clear();
    }
}

void CryptoManager::secureClear(vector<unsigned char>& buffer) {
    if (!buffer.empty()) {
        sodium_memzero(buffer.data(), buffer.size());
        buffer.clear();
    }
}

string CryptoManager::generateRandomHex(size_t numBytes) {
    vector<unsigned char> bytes(numBytes);
    if (numBytes > 0) {
        randombytes_buf(bytes.data(), numBytes);
    }
    string hex = bytesToHex(bytes);
    secureClear(bytes);
    return hex;
}

string CryptoManager::hashPassword(const string& password) {
    char hashed[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(hashed,
                          password.c_str(),
                          password.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        sodium_memzero(hashed, sizeof(hashed));
        return "";
    }
    string result(hashed);
    sodium_memzero(hashed, sizeof(hashed));
    return result;
}

bool CryptoManager::verifyPassword(const string& password, const string& storedHash) {
    if (storedHash.empty() || storedHash.size() >= crypto_pwhash_STRBYTES) {
        return false;
    }
    return crypto_pwhash_str_verify(storedHash.c_str(),
                                    password.c_str(),
                                    password.size()) == 0;
}

CryptoManager::KdfSettings CryptoManager::createDefaultKdfSettings() {
    KdfSettings settings;
    settings.saltHex   = generateRandomHex(crypto_pwhash_SALTBYTES);
    settings.opsLimit  = crypto_pwhash_OPSLIMIT_INTERACTIVE;
    settings.memLimit  = crypto_pwhash_MEMLIMIT_INTERACTIVE;
    settings.algorithm = crypto_pwhash_ALG_ARGON2ID13;
    return settings;
}

bool CryptoManager::deriveKey(const string& password,
                              const KdfSettings& settings,
                              vector<unsigned char>& outKey) {
    vector<unsigned char> salt;
    if (!hexToBytes(settings.saltHex, salt) || salt.size() != crypto_pwhash_SALTBYTES) {
        return false;
    }

    outKey.assign(KEY_BYTES, 0);
    int rc = crypto_pwhash(outKey.data(),
                           outKey.size(),
                           password.c_str(),
                           password.size(),
                           salt.data(),
                           settings.opsLimit,
                           settings.memLimit,
                           settings.algorithm);
    if (rc != 0) {
        secureClear(outKey);
        return false;
    }
    return true;
}

bool CryptoManager::encryptBytes(const vector<unsigned char>& plainData,
                                 const vector<unsigned char>& key,
                                 vector<unsigned char>& outEncrypted) {
    outEncrypted.clear();
    if (key.size() != KEY_BYTES) {
        return false;
    }

    crypto_secretstream_xchacha20poly1305_state state;
    unsigned char header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    if (crypto_secretstream_xchacha20poly1305_init_push(&state, header, key.data()) != 0) {
        return false;
    }

    outEncrypted.insert(outEncrypted.end(), header, header + sizeof(header));

    size_t offset = 0;
    vector<unsigned char> cipherChunk(CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES);

    do {
        size_t remaining = plainData.size() - offset;
        size_t chunkLen = min(remaining, CHUNK_SIZE);
        bool isLast = (offset + chunkLen == plainData.size());
        unsigned char tag = isLast ? crypto_secretstream_xchacha20poly1305_TAG_FINAL : 0;

        const unsigned char* src = (chunkLen > 0) ? (plainData.data() + offset) : nullptr;
        unsigned long long outLen = 0;

        if (crypto_secretstream_xchacha20poly1305_push(
                &state,
                cipherChunk.data(), &outLen,
                src, static_cast<unsigned long long>(chunkLen),
                nullptr, 0, tag) != 0) {
            secureClear(cipherChunk);
            secureClear(outEncrypted);
            sodium_memzero(&state, sizeof(state));
            return false;
        }

        outEncrypted.insert(outEncrypted.end(), cipherChunk.data(), cipherChunk.data() + outLen);
        offset += chunkLen;
    } while (offset < plainData.size());

    secureClear(cipherChunk);
    sodium_memzero(&state, sizeof(state));
    return true;
}

bool CryptoManager::decryptBytes(const vector<unsigned char>& encryptedData,
                                 const vector<unsigned char>& key,
                                 vector<unsigned char>& outPlain) {
    outPlain.clear();
    if (key.size() != KEY_BYTES ||
        encryptedData.size() < crypto_secretstream_xchacha20poly1305_HEADERBYTES) {
        return false;
    }

    crypto_secretstream_xchacha20poly1305_state state;
    if (crypto_secretstream_xchacha20poly1305_init_pull(&state, encryptedData.data(), key.data()) != 0) {
        sodium_memzero(&state, sizeof(state));
        return false;
    }

    const size_t encChunkSize = CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES;
    size_t offset = crypto_secretstream_xchacha20poly1305_HEADERBYTES;
    vector<unsigned char> plainChunk(CHUNK_SIZE);
    bool sawFinalTag = false;

    while (offset < encryptedData.size()) {
        if (sawFinalTag) {
            secureClear(plainChunk);
            secureClear(outPlain);
            sodium_memzero(&state, sizeof(state));
            return false;
        }

        size_t chunkLen = min(encryptedData.size() - offset, encChunkSize);
        unsigned long long outLen = 0;
        unsigned char tag = 0;

        if (crypto_secretstream_xchacha20poly1305_pull(
                &state,
                plainChunk.data(), &outLen, &tag,
                encryptedData.data() + offset, static_cast<unsigned long long>(chunkLen),
                nullptr, 0) != 0) {
            secureClear(plainChunk);
            secureClear(outPlain);
            sodium_memzero(&state, sizeof(state));
            return false;
        }

        if (outLen > 0) {
            outPlain.insert(outPlain.end(), plainChunk.data(), plainChunk.data() + outLen);
        }

        offset += chunkLen;
        if (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) {
            sawFinalTag = true;
        }
    }

    secureClear(plainChunk);
    sodium_memzero(&state, sizeof(state));

    if (!sawFinalTag || offset != encryptedData.size()) {
        secureClear(outPlain);
        return false;
    }
    return true;
}

bool CryptoManager::decryptFileToDisk(const string& inputPath,
                                      const string& outputPath,
                                      const vector<unsigned char>& key) {
    if (key.size() != KEY_BYTES) return false;

    ifstream inFile(inputPath, ios::binary);
    if (!inFile.is_open()) return false;

    unsigned char header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    inFile.read(reinterpret_cast<char*>(header), sizeof(header));
    if (static_cast<size_t>(inFile.gcount()) != sizeof(header)) return false;

    crypto_secretstream_xchacha20poly1305_state state;
    if (crypto_secretstream_xchacha20poly1305_init_pull(&state, header, key.data()) != 0) {
        sodium_memzero(&state, sizeof(state));
        return false;
    }

    ofstream outFile(outputPath, ios::binary | ios::trunc);
    if (!outFile.is_open()) {
        sodium_memzero(&state, sizeof(state));
        return false;
    }

    const size_t encChunkSize = CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES;
    vector<unsigned char> inBuf(encChunkSize);
    vector<unsigned char> outBuf(CHUNK_SIZE);
    bool success = true;
    bool sawFinalTag = false;

    while (true) {
        inFile.read(reinterpret_cast<char*>(inBuf.data()), static_cast<streamsize>(encChunkSize));
        size_t bytesRead = static_cast<size_t>(inFile.gcount());

        if (bytesRead == 0) {
            if (!sawFinalTag) success = false;
            break;
        }
        if (sawFinalTag) {
            success = false;
            break;
        }

        unsigned long long outLen = 0;
        unsigned char tag = 0;
        if (crypto_secretstream_xchacha20poly1305_pull(
                &state,
                outBuf.data(), &outLen, &tag,
                inBuf.data(), static_cast<unsigned long long>(bytesRead),
                nullptr, 0) != 0) {
            success = false;
            break;
        }

        if (outLen > 0) {
            outFile.write(reinterpret_cast<const char*>(outBuf.data()), static_cast<streamsize>(outLen));
            if (!outFile.good()) {
                success = false;
                break;
            }
        }

        if (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) {
            sawFinalTag = true;
            if (inFile.peek() != ifstream::traits_type::eof()) {
                success = false;
            }
            break;
        }
    }

    secureClear(inBuf);
    secureClear(outBuf);
    sodium_memzero(&state, sizeof(state));
    inFile.close();
    outFile.close();

    if (!success || !sawFinalTag) {
        if (fs::exists(outputPath)) fs::remove(outputPath);
        return false;
    }
    return true;
}

bool CryptoManager::decryptFileToMemory(const string& inputPath,
                                        const vector<unsigned char>& key,
                                        vector<unsigned char>& outPlain) {
    outPlain.clear();
    if (key.size() != KEY_BYTES) return false;

    ifstream inFile(inputPath, ios::binary);
    if (!inFile.is_open()) return false;

    unsigned char header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    inFile.read(reinterpret_cast<char*>(header), sizeof(header));
    if (static_cast<size_t>(inFile.gcount()) != sizeof(header)) return false;

    crypto_secretstream_xchacha20poly1305_state state;
    if (crypto_secretstream_xchacha20poly1305_init_pull(&state, header, key.data()) != 0) {
        sodium_memzero(&state, sizeof(state));
        return false;
    }

    const size_t encChunkSize = CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES;
    vector<unsigned char> inBuf(encChunkSize);
    vector<unsigned char> plainChunk(CHUNK_SIZE);
    bool success = true;
    bool sawFinalTag = false;

    while (true) {
        inFile.read(reinterpret_cast<char*>(inBuf.data()), static_cast<streamsize>(encChunkSize));
        size_t bytesRead = static_cast<size_t>(inFile.gcount());

        if (bytesRead == 0) {
            if (!sawFinalTag) success = false;
            break;
        }
        if (sawFinalTag) {
            success = false;
            break;
        }

        unsigned long long outLen = 0;
        unsigned char tag = 0;
        if (crypto_secretstream_xchacha20poly1305_pull(
                &state,
                plainChunk.data(), &outLen, &tag,
                inBuf.data(), static_cast<unsigned long long>(bytesRead),
                nullptr, 0) != 0) {
            success = false;
            break;
        }

        if (outLen > 0) {
            outPlain.insert(outPlain.end(), plainChunk.data(), plainChunk.data() + outLen);
        }

        if (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) {
            sawFinalTag = true;
            if (inFile.peek() != ifstream::traits_type::eof()) {
                success = false;
            }
            break;
        }
    }

    secureClear(inBuf);
    secureClear(plainChunk);
    sodium_memzero(&state, sizeof(state));
    inFile.close();

    if (!success || !sawFinalTag) {
        secureClear(outPlain);
        return false;
    }
    return true;
}

bool CryptoManager::reEncryptFile(const string& inputPath,
                                  const string& outputPath,
                                  const vector<unsigned char>& oldKey,
                                  const vector<unsigned char>& newKey) {
    if (oldKey.size() != KEY_BYTES || newKey.size() != KEY_BYTES) return false;

    ifstream inFile(inputPath, ios::binary);
    if (!inFile.is_open()) return false;

    unsigned char inHeader[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    inFile.read(reinterpret_cast<char*>(inHeader), sizeof(inHeader));
    if (static_cast<size_t>(inFile.gcount()) != sizeof(inHeader)) return false;

    crypto_secretstream_xchacha20poly1305_state pullState;
    if (crypto_secretstream_xchacha20poly1305_init_pull(&pullState, inHeader, oldKey.data()) != 0) {
        sodium_memzero(&pullState, sizeof(pullState));
        return false;
    }

    ofstream outFile(outputPath, ios::binary | ios::trunc);
    if (!outFile.is_open()) {
        sodium_memzero(&pullState, sizeof(pullState));
        return false;
    }

    crypto_secretstream_xchacha20poly1305_state pushState;
    unsigned char outHeader[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    if (crypto_secretstream_xchacha20poly1305_init_push(&pushState, outHeader, newKey.data()) != 0) {
        sodium_memzero(&pullState, sizeof(pullState));
        sodium_memzero(&pushState, sizeof(pushState));
        return false;
    }

    outFile.write(reinterpret_cast<const char*>(outHeader), sizeof(outHeader));
    if (!outFile.good()) {
        sodium_memzero(&pullState, sizeof(pullState));
        sodium_memzero(&pushState, sizeof(pushState));
        return false;
    }

    const size_t encChunkSize = CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES;
    vector<unsigned char> encIn(encChunkSize);
    vector<unsigned char> plainBuf(CHUNK_SIZE);
    vector<unsigned char> encOut(encChunkSize);
    bool success = true;
    bool sawFinalTag = false;

    while (true) {
        inFile.read(reinterpret_cast<char*>(encIn.data()), static_cast<streamsize>(encChunkSize));
        size_t bytesRead = static_cast<size_t>(inFile.gcount());

        if (bytesRead == 0) {
            if (!sawFinalTag) success = false;
            break;
        }
        if (sawFinalTag) {
            success = false;
            break;
        }

        unsigned long long plainLen = 0;
        unsigned char tag = 0;
        if (crypto_secretstream_xchacha20poly1305_pull(
                &pullState,
                plainBuf.data(), &plainLen, &tag,
                encIn.data(), static_cast<unsigned long long>(bytesRead),
                nullptr, 0) != 0) {
            success = false;
            break;
        }

        unsigned long long outLen = 0;
        unsigned char outTag = (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL)
                                   ? crypto_secretstream_xchacha20poly1305_TAG_FINAL
                                   : 0;
        if (crypto_secretstream_xchacha20poly1305_push(
                &pushState,
                encOut.data(), &outLen,
                plainBuf.data(), plainLen,
                nullptr, 0, outTag) != 0) {
            success = false;
            break;
        }

        outFile.write(reinterpret_cast<const char*>(encOut.data()), static_cast<streamsize>(outLen));
        if (!outFile.good()) {
            success = false;
            break;
        }

        if (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) {
            sawFinalTag = true;
            if (inFile.peek() != ifstream::traits_type::eof()) {
                success = false;
            }
            break;
        }
    }

    secureClear(encIn);
    secureClear(plainBuf);
    secureClear(encOut);
    sodium_memzero(&pullState, sizeof(pullState));
    sodium_memzero(&pushState, sizeof(pushState));
    inFile.close();
    outFile.close();

    if (!success || !sawFinalTag) {
        if (fs::exists(outputPath)) fs::remove(outputPath);
        return false;
    }
    return true;
}

bool CryptoManager::verifyEncryptedFile(const string& inputPath,
                                        const vector<unsigned char>& key) {
    if (key.size() != KEY_BYTES) return false;

    ifstream inFile(inputPath, ios::binary);
    if (!inFile.is_open()) return false;

    unsigned char header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
    inFile.read(reinterpret_cast<char*>(header), sizeof(header));
    if (static_cast<size_t>(inFile.gcount()) != sizeof(header)) return false;

    crypto_secretstream_xchacha20poly1305_state state;
    if (crypto_secretstream_xchacha20poly1305_init_pull(&state, header, key.data()) != 0) {
        sodium_memzero(&state, sizeof(state));
        return false;
    }

    const size_t encChunkSize = CHUNK_SIZE + crypto_secretstream_xchacha20poly1305_ABYTES;
    vector<unsigned char> inBuf(encChunkSize);
    vector<unsigned char> plainChunk(CHUNK_SIZE);
    bool success = true;
    bool sawFinalTag = false;

    while (true) {
        inFile.read(reinterpret_cast<char*>(inBuf.data()), static_cast<streamsize>(encChunkSize));
        size_t bytesRead = static_cast<size_t>(inFile.gcount());

        if (bytesRead == 0) {
            if (!sawFinalTag) success = false;
            break;
        }
        if (sawFinalTag) {
            success = false;
            break;
        }

        unsigned long long outLen = 0;
        unsigned char tag = 0;
        if (crypto_secretstream_xchacha20poly1305_pull(
                &state,
                plainChunk.data(), &outLen, &tag,
                inBuf.data(), static_cast<unsigned long long>(bytesRead),
                nullptr, 0) != 0) {
            success = false;
            break;
        }

        if (tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) {
            sawFinalTag = true;
            if (inFile.peek() != ifstream::traits_type::eof()) {
                success = false;
            }
            break;
        }
    }

    secureClear(inBuf);
    secureClear(plainChunk);
    sodium_memzero(&state, sizeof(state));
    inFile.close();
    return success && sawFinalTag;
}
