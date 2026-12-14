// ============================================================
// FileProcessor.cpp — Polymorphic libsodium encryption/decryption
// ============================================================

#include "FileProcessor.h"
#include "CryptoManager.h"

using namespace std;

FileProcessor::FileProcessor(const vector<unsigned char>& key)
    : encryptionKey(key), lastSucceeded(false) {
}

FileProcessor::~FileProcessor() {
    CryptoManager::secureClear(encryptionKey);
}

bool FileProcessor::didLastOperationSucceed() const {
    return lastSucceeded;
}

Encryptor::Encryptor(const vector<unsigned char>& key)
    : FileProcessor(key) {
}

vector<unsigned char> Encryptor::process(const vector<unsigned char>& data) {
    vector<unsigned char> encrypted;
    lastSucceeded = CryptoManager::encryptBytes(data, encryptionKey, encrypted);
    return encrypted;
}

Decryptor::Decryptor(const vector<unsigned char>& key)
    : FileProcessor(key) {
}

vector<unsigned char> Decryptor::process(const vector<unsigned char>& data) {
    vector<unsigned char> plain;
    lastSucceeded = CryptoManager::decryptBytes(data, encryptionKey, plain);
    return plain;
}

bool Decryptor::decryptFileToMemory(const string& inputPath,
                                    vector<unsigned char>& outPlain) {
    lastSucceeded = CryptoManager::decryptFileToMemory(inputPath, encryptionKey, outPlain);
    return lastSucceeded;
}

bool Decryptor::decryptFileToDisk(const string& inputPath,
                                  const string& outputPath) {
    lastSucceeded = CryptoManager::decryptFileToDisk(inputPath, outputPath, encryptionKey);
    return lastSucceeded;
}
