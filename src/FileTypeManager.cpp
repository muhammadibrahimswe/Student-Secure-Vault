// ============================================================
// FileTypeManager.cpp — Supported file type registry (pure logic)
// ============================================================

#include "FileTypeManager.h"
#include <filesystem>
#include <cctype>

using namespace std;
namespace fs = std::filesystem;

const vector<FileTypeManager::FileTypeGroup>& FileTypeManager::getSupportedGroups() {
    static const vector<FileTypeGroup> groups = {
        { "Text",          { ".txt", ".rtf", ".md" } },
        { "Documents",     { ".doc", ".docx", ".pdf", ".odt" } },
        { "Spreadsheets",  { ".xls", ".xlsx", ".csv", ".ods" } },
        { "Presentations", { ".ppt", ".pptx", ".odp" } },
        { "Images",        { ".jpg", ".jpeg", ".png", ".gif", ".bmp", ".webp", ".svg", ".ico", ".tiff" } },
        { "Audio",         { ".mp3", ".wav", ".aac", ".flac", ".ogg", ".m4a" } },
        { "Video",         { ".mp4", ".avi", ".mkv", ".mov", ".wmv", ".webm", ".flv" } },
        { "Archives",      { ".zip", ".rar", ".7z", ".tar", ".gz" } }
    };
    return groups;
}

string FileTypeManager::getExtension(const string& filename) {
    string ext = fs::path(filename).extension().string();
    for (size_t i = 0; i < ext.size(); i++) {
        ext[i] = static_cast<char>(tolower(static_cast<unsigned char>(ext[i])));
    }
    return ext;
}

bool FileTypeManager::isSupported(const string& filename) {
    return getTypeGroup(filename) != "Unsupported";
}

string FileTypeManager::getTypeGroup(const string& filename) {
    string ext = getExtension(filename);
    if (ext.empty()) {
        return "Unsupported";
    }

    const vector<FileTypeGroup>& groups = getSupportedGroups();
    for (size_t i = 0; i < groups.size(); i++) {
        for (size_t j = 0; j < groups[i].extensions.size(); j++) {
            if (groups[i].extensions[j] == ext) {
                return groups[i].categoryName;
            }
        }
    }
    return "Unsupported";
}

string FileTypeManager::getMimeType(const string& filename) {
    string ext = getExtension(filename);

    // Text & Documents
    if (ext == ".txt" || ext == ".md") return "text/plain; charset=utf-8";
    if (ext == ".csv") return "text/csv; charset=utf-8";
    if (ext == ".rtf") return "application/rtf";
    if (ext == ".pdf") return "application/pdf";

    // Images
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".png") return "image/png";
    if (ext == ".gif") return "image/gif";
    if (ext == ".bmp") return "image/bmp";
    if (ext == ".webp") return "image/webp";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".tiff") return "image/tiff";

    // Audio
    if (ext == ".mp3") return "audio/mpeg";
    if (ext == ".wav") return "audio/wav";
    if (ext == ".aac") return "audio/aac";
    if (ext == ".flac") return "audio/flac";
    if (ext == ".ogg") return "audio/ogg";
    if (ext == ".m4a") return "audio/mp4";

    // Video
    if (ext == ".mp4") return "video/mp4";
    if (ext == ".webm") return "video/webm";
    if (ext == ".mov") return "video/quicktime";
    if (ext == ".avi") return "video/x-msvideo";
    if (ext == ".mkv") return "video/x-matroska";
    if (ext == ".wmv") return "video/x-ms-wmv";
    if (ext == ".flv") return "video/x-flv";

    return "application/octet-stream";
}
