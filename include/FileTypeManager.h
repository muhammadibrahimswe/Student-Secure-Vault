#pragma once
// ================================================================
// FileTypeManager.h — Supported file extensions & MIME type lookup
//
// OOP Concept: ENCAPSULATION
// Pure logic class with zero UI code. Provides extension checks,
// type grouping, and MIME types for the frontend viewer.
// ================================================================

#include <string>
#include <vector>

class FileTypeManager {
public:
    struct FileTypeGroup {
        std::string categoryName;
        std::vector<std::string> extensions;
    };

    // Returns all 8 supported file type groups and their extensions
    static const std::vector<FileTypeGroup>& getSupportedGroups();

    // Extracts lowercase extension (e.g., ".pdf") from a filename
    static std::string getExtension(const std::string& filename);

    // Checks if a filename has a supported extension (case-insensitive)
    static bool isSupported(const std::string& filename);

    // Returns the file type group (e.g., "Documents", "Images") or "Unsupported"
    static std::string getTypeGroup(const std::string& filename);

    // Returns the HTTP Content-Type / MIME type for browser preview & export
    static std::string getMimeType(const std::string& filename);
};
