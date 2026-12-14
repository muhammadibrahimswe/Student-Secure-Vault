#pragma once
// ================================================================
// FileProcessor.h — Abstract base class + derived Encryptor/Decryptor
//
// OOP Concepts demonstrated:
//   ABSTRACTION  — FileProcessor is abstract (pure virtual process()).
//   INHERITANCE  — Encryptor and Decryptor inherit from FileProcessor.
//   POLYMORPHISM — Both override process() for XChaCha20-Poly1305.
// ================================================================

#include <vector>
#include <string>

class FileProcessor {
protected:
    std::vector<unsigned char> encryptionKey;
    bool lastSucceeded;

public:
    FileProcessor(const std::vector<unsigned char>& key);
    virtual ~FileProcessor();

    virtual std::vector<unsigned char> process(const std::vector<unsigned char>& data) = 0;
    bool didLastOperationSucceed() const;
};

class Encryptor : public FileProcessor {
public:
    Encryptor(const std::vector<unsigned char>& key);
    std::vector<unsigned char> process(const std::vector<unsigned char>& data) override;
};

class Decryptor : public FileProcessor {
public:
    Decryptor(const std::vector<unsigned char>& key);
    std::vector<unsigned char> process(const std::vector<unsigned char>& data) override;
    bool decryptFileToMemory(const std::string& inputPath,
                             std::vector<unsigned char>& outPlain);
    bool decryptFileToDisk(const std::string& inputPath,
                           const std::string& outputPath);
};
