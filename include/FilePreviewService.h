#pragma once
// ================================================================
// FilePreviewService.h — Pure logic in-memory file preview parser
//
// OOP Concept: ENCAPSULATION
// Extracts readable previews or metadata from decrypted bytes in
// memory without writing plaintext to disk and without any UI code.
// ================================================================

#include <string>
#include <vector>

class FilePreviewService {
public:
    struct PreviewData {
        // One of: "text", "csv", "image", "pdf", "audio", "video", "archive", "summary"
        std::string mode;
        std::string textContent;
        std::vector<std::string> tableHeaders;
        std::vector<std::vector<std::string>> tableRows;
        std::vector<std::pair<std::string, std::string>> details;
        std::string note;
    };

    static PreviewData buildPreview(const std::string& originalFilename,
                                    const std::vector<unsigned char>& plainData);
};
