// ============================================================
// FilePreviewService.cpp — Pure logic file preview extractor
// ============================================================

#include "FilePreviewService.h"
#include "FileTypeManager.h"

#include <zlib.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>

using namespace std;

namespace {

uint16_t readLE16(const unsigned char* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readLE32(const unsigned char* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

uint32_t readBE32(const unsigned char* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

string formatBytes(size_t bytes) {
    stringstream ss;
    if (bytes >= 1048576) {
        ss << fixed << setprecision(2) << static_cast<double>(bytes) / 1048576.0 << " MB";
    } else if (bytes >= 1024) {
        ss << fixed << setprecision(1) << static_cast<double>(bytes) / 1024.0 << " KB";
    } else {
        ss << bytes << " B";
    }
    return ss.str();
}

// Decodes UTF-8 (with optional BOM) or UTF-16LE/BE text into clean UTF-8
string decodeTextBytes(const vector<unsigned char>& data) {
    if (data.empty()) return "";

    // UTF-8 BOM
    if (data.size() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        return string(reinterpret_cast<const char*>(data.data() + 3), data.size() - 3);
    }

    // UTF-16LE / UTF-16BE BOM (common in Windows Notepad files)
    bool isLE = (data.size() >= 2 && data[0] == 0xFF && data[1] == 0xFE);
    bool isBE = (data.size() >= 2 && data[0] == 0xFE && data[1] == 0xFF);
    if (isLE || isBE) {
        string utf8;
        for (size_t i = 2; i + 1 < data.size(); i += 2) {
            uint16_t ch = isLE
                ? (static_cast<uint16_t>(data[i]) | (static_cast<uint16_t>(data[i + 1]) << 8))
                : ((static_cast<uint16_t>(data[i]) << 8) | static_cast<uint16_t>(data[i + 1]));
            if (ch == 0) continue;
            if (ch < 0x80) {
                utf8 += static_cast<char>(ch);
            } else if (ch < 0x800) {
                utf8 += static_cast<char>(0xC0 | (ch >> 6));
                utf8 += static_cast<char>(0x80 | (ch & 0x3F));
            } else {
                utf8 += static_cast<char>(0xE0 | (ch >> 12));
                utf8 += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
                utf8 += static_cast<char>(0x80 | (ch & 0x3F));
            }
        }
        return utf8;
    }

    return string(reinterpret_cast<const char*>(data.data()), data.size());
}

string extractPlainTextFromRtf(const vector<unsigned char>& data) {
    string rtf(reinterpret_cast<const char*>(data.data()), data.size());
    string out;
    int groupDepth = 0;
    int skipDepth = -1;

    for (size_t i = 0; i < rtf.size(); i++) {
        char c = rtf[i];
        if (c == '{') { groupDepth++; continue; }
        if (c == '}') {
            if (skipDepth == groupDepth) skipDepth = -1;
            if (groupDepth > 0) groupDepth--;
            continue;
        }
        if (skipDepth != -1 && groupDepth >= skipDepth) continue;
        if (c == '\r' || c == '\n') continue;

        if (c == '\\' && i + 1 < rtf.size()) {
            char next = rtf[i + 1];
            if (next == '\\' || next == '{' || next == '}') {
                out += next;
                i++;
                continue;
            }
            if (next == '\'' && i + 3 < rtf.size()) {
                string hexByte = rtf.substr(i + 2, 2);
                char* endPtr = nullptr;
                long val = strtol(hexByte.c_str(), &endPtr, 16);
                if (endPtr != hexByte.c_str()) {
                    out += static_cast<char>(val);
                }
                i += 3;
                continue;
            }
            if (next == '*') {
                skipDepth = groupDepth;
                i++;
                continue;
            }
            size_t j = i + 1;
            while (j < rtf.size() && isalpha(static_cast<unsigned char>(rtf[j]))) j++;
            string word = rtf.substr(i + 1, j - (i + 1));
            if (j < rtf.size() && (rtf[j] == '-' || isdigit(static_cast<unsigned char>(rtf[j])))) {
                j++;
                while (j < rtf.size() && isdigit(static_cast<unsigned char>(rtf[j]))) j++;
            }
            if (j < rtf.size() && rtf[j] == ' ') j++;
            if (word == "par" || word == "line") out += '\n';
            else if (word == "tab") out += '\t';
            else if (word == "fonttbl" || word == "colortbl" ||
                     word == "stylesheet" || word == "info" || word == "pict") {
                skipDepth = groupDepth;
            }
            i = j - 1;
            continue;
        }
        out += c;
    }
    return out;
}

vector<string> parseCsvRow(const string& line) {
    vector<string> cells;
    string cell;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];
        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                cell += '"';
                i++;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == ',' && !inQuotes) {
            cells.push_back(cell);
            cell.clear();
        } else {
            cell += c;
        }
    }
    cells.push_back(cell);
    return cells;
}

bool inflateRawBuffer(const unsigned char* src, size_t srcLen,
                      int windowBits, vector<unsigned char>& out) {
    out.clear();
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    zs.next_in = const_cast<Bytef*>(src);
    zs.avail_in = static_cast<uInt>(srcLen);

    if (inflateInit2(&zs, windowBits) != Z_OK) return false;

    unsigned char buf[16384];
    int ret = Z_OK;
    const size_t maxOutput = 16 * 1024 * 1024;

    do {
        zs.next_out = buf;
        zs.avail_out = sizeof(buf);
        ret = inflate(&zs, 0);
        size_t have = sizeof(buf) - zs.avail_out;
        if (have > 0) {
            if (out.size() + have > maxOutput) {
                inflateEnd(&zs);
                return false;
            }
            out.insert(out.end(), buf, buf + have);
        }
    } while (ret == Z_OK);

    inflateEnd(&zs);
    return (ret == Z_STREAM_END);
}

struct ZipEntry {
    string filename;
    uint16_t method;
    uint32_t compressedSize;
    uint32_t uncompressedSize;
    uint32_t localHeaderOffset;
};

bool parseZipEntries(const vector<unsigned char>& data, vector<ZipEntry>& entries) {
    entries.clear();
    if (data.size() < 22) return false;

    size_t minOffset = (data.size() > 65557) ? (data.size() - 65557) : 0;
    size_t eocdPos = string::npos;
    for (size_t i = data.size() - 22;; i--) {
        if (data[i] == 0x50 && data[i + 1] == 0x4B &&
            data[i + 2] == 0x05 && data[i + 3] == 0x06) {
            eocdPos = i;
            break;
        }
        if (i == minOffset) break;
    }
    if (eocdPos == string::npos) return false;

    uint16_t totalEntries = readLE16(&data[eocdPos + 10]);
    uint32_t cdOffset = readLE32(&data[eocdPos + 16]);
    if (cdOffset >= data.size()) return false;

    size_t pos = cdOffset;
    for (uint16_t i = 0; i < totalEntries; i++) {
        if (pos + 46 > data.size()) break;
        if (data[pos] != 0x50 || data[pos + 1] != 0x4B ||
            data[pos + 2] != 0x01 || data[pos + 3] != 0x02) break;

        uint16_t method = readLE16(&data[pos + 10]);
        uint32_t compSize = readLE32(&data[pos + 20]);
        uint32_t uncompSize = readLE32(&data[pos + 24]);
        uint16_t nameLen = readLE16(&data[pos + 28]);
        uint16_t extraLen = readLE16(&data[pos + 30]);
        uint16_t commentLen = readLE16(&data[pos + 32]);
        uint32_t localOff = readLE32(&data[pos + 42]);

        if (pos + 46 + nameLen > data.size()) break;
        string name(reinterpret_cast<const char*>(&data[pos + 46]), nameLen);
        entries.push_back({ name, method, compSize, uncompSize, localOff });
        pos += 46 + nameLen + extraLen + commentLen;
    }
    return !entries.empty();
}

bool extractZipEntry(const vector<unsigned char>& zipData,
                     const ZipEntry& entry,
                     vector<unsigned char>& outData) {
    outData.clear();
    size_t off = entry.localHeaderOffset;
    if (off + 30 > zipData.size()) return false;
    if (zipData[off] != 0x50 || zipData[off + 1] != 0x4B ||
        zipData[off + 2] != 0x03 || zipData[off + 3] != 0x04) return false;

    uint16_t nameLen = readLE16(&zipData[off + 26]);
    uint16_t extraLen = readLE16(&zipData[off + 28]);
    size_t payloadOff = off + 30 + nameLen + extraLen;
    if (payloadOff + entry.compressedSize > zipData.size()) return false;

    if (entry.method == 0) {
        outData.assign(zipData.begin() + static_cast<ptrdiff_t>(payloadOff),
                       zipData.begin() + static_cast<ptrdiff_t>(payloadOff + entry.compressedSize));
        return true;
    }
    if (entry.method == 8) {
        return inflateRawBuffer(&zipData[payloadOff], entry.compressedSize, -MAX_WBITS, outData);
    }
    return false;
}

string decodeXmlEntities(const string& xml) {
    string out;
    out.reserve(xml.size());
    for (size_t i = 0; i < xml.size(); i++) {
        if (xml[i] == '&') {
            if (xml.compare(i, 4, "&lt;") == 0) { out += '<'; i += 3; continue; }
            if (xml.compare(i, 4, "&gt;") == 0) { out += '>'; i += 3; continue; }
            if (xml.compare(i, 5, "&amp;") == 0) { out += '&'; i += 4; continue; }
            if (xml.compare(i, 6, "&quot;") == 0) { out += '"'; i += 5; continue; }
            if (xml.compare(i, 6, "&apos;") == 0) { out += '\''; i += 5; continue; }
        }
        out += xml[i];
    }
    return out;
}

string extractTextFromXml(const string& xml) {
    string out;
    bool inTag = false;
    string tagName;

    for (size_t i = 0; i < xml.size(); i++) {
        char c = xml[i];
        if (c == '<') {
            inTag = true;
            tagName.clear();
            continue;
        }
        if (c == '>') {
            inTag = false;
            if (tagName == "/w:p" || tagName == "/text:p" || tagName == "/a:p" ||
                tagName == "/row" || tagName == "/table:table-row") {
                out += '\n';
            } else if (tagName == "/w:tc" || tagName == "/c" || tagName == "/table:table-cell") {
                out += '\t';
            } else if (tagName == "w:tab/" || tagName == "text:tab/") {
                out += '\t';
            }
            continue;
        }
        if (inTag) {
            if (!isspace(static_cast<unsigned char>(c))) tagName += c;
            else tagName += ' ';
            continue;
        }
        out += c;
    }
    return decodeXmlEntities(out);
}

// Parses XLSX sharedStrings.xml and worksheet XML into table rows
bool buildXlsxTable(const vector<unsigned char>& zipData,
                    const vector<ZipEntry>& entries,
                    FilePreviewService::PreviewData& res) {
    vector<string> sharedStrings;
    const ZipEntry* sheetEntry = nullptr;

    for (const auto& e : entries) {
        if (e.filename == "xl/sharedStrings.xml") {
            vector<unsigned char> xmlBytes;
            if (extractZipEntry(zipData, e, xmlBytes)) {
                string xml(reinterpret_cast<const char*>(xmlBytes.data()), xmlBytes.size());
                size_t pos = 0;
                while ((pos = xml.find("<si", pos)) != string::npos) {
                    size_t gt = xml.find('>', pos);
                    size_t endSi = xml.find("</si>", pos);
                    if (gt == string::npos || endSi == string::npos) break;
                    sharedStrings.push_back(extractTextFromXml(xml.substr(gt + 1, endSi - gt - 1)));
                    pos = endSi + 5;
                }
            }
        } else if (e.filename == "xl/worksheets/sheet1.xml") {
            sheetEntry = &e;
        }
    }

    if (sheetEntry == nullptr) return false;

    vector<unsigned char> sheetBytes;
    if (!extractZipEntry(zipData, *sheetEntry, sheetBytes)) return false;

    string xml(reinterpret_cast<const char*>(sheetBytes.data()), sheetBytes.size());
    vector<vector<string>> rows;
    size_t rowPos = 0;

    while ((rowPos = xml.find("<row", rowPos)) != string::npos && rows.size() < 201) {
        size_t rowStart = xml.find('>', rowPos);
        size_t rowEnd = xml.find("</row>", rowPos);
        if (rowStart == string::npos || rowEnd == string::npos) break;

        string rowXml = xml.substr(rowStart + 1, rowEnd - rowStart - 1);
        vector<string> cells;
        size_t cPos = 0;

        while ((cPos = rowXml.find("<c", cPos)) != string::npos) {
            if (cPos + 2 < rowXml.size() &&
                !isspace(static_cast<unsigned char>(rowXml[cPos + 2])) &&
                rowXml[cPos + 2] != '>') {
                cPos += 2;
                continue;
            }
            size_t cOpenEnd = rowXml.find('>', cPos);
            if (cOpenEnd == string::npos) break;
            bool selfClosing = (cOpenEnd > cPos && rowXml[cOpenEnd - 1] == '/');
            string cAttrs = rowXml.substr(cPos, cOpenEnd - cPos);
            size_t cClose = selfClosing ? cOpenEnd : rowXml.find("</c>", cOpenEnd);
            if (cClose == string::npos) break;

            string cellVal;
            if (!selfClosing) {
                string inner = rowXml.substr(cOpenEnd + 1, cClose - cOpenEnd - 1);
                bool isShared = (cAttrs.find("t=\"s\"") != string::npos);
                size_t vStart = inner.find("<v>");
                size_t vEnd = inner.find("</v>");
                if (vStart != string::npos && vEnd != string::npos && vEnd > vStart + 3) {
                    string rawV = inner.substr(vStart + 3, vEnd - vStart - 3);
                    if (isShared) {
                        try {
                            size_t idx = stoull(rawV);
                            cellVal = (idx < sharedStrings.size()) ? sharedStrings[idx] : rawV;
                        } catch (...) {
                            cellVal = rawV;
                        }
                    } else {
                        cellVal = rawV;
                    }
                } else {
                    cellVal = extractTextFromXml(inner);
                }
            }
            cells.push_back(cellVal);
            cPos = cClose + 1;
        }

        if (!cells.empty()) rows.push_back(cells);
        rowPos = rowEnd + 6;
    }

    if (rows.empty()) return false;

    size_t maxCols = 0;
    for (const auto& r : rows) maxCols = max(maxCols, r.size());
    for (auto& r : rows) r.resize(maxCols, "");

    res.mode = "csv";
    res.tableHeaders = rows[0];
    for (size_t i = 1; i < rows.size(); i++) {
        res.tableRows.push_back(rows[i]);
    }
    return true;
}

// Extracts readable ASCII / UTF-16LE text runs from legacy binary .doc / .xls / .ppt
string extractBinaryOfficeText(const vector<unsigned char>& data) {
    string out;
    string run;

    // Collect UTF-16LE printable runs (length >= 4)
    for (size_t i = 0; i + 1 < data.size(); i += 2) {
        unsigned char lo = data[i];
        unsigned char hi = data[i + 1];
        if (hi == 0 && ((lo >= 32 && lo <= 126) || lo == '\r' || lo == '\n' || lo == '\t')) {
            run += (lo == '\r') ? '\n' : static_cast<char>(lo);
        } else {
            if (run.size() >= 6) {
                out += run + "\n";
            }
            run.clear();
        }
        if (out.size() > 16000) break;
    }
    if (run.size() >= 6) out += run + "\n";

    // Also collect ASCII runs if little UTF-16LE text was found
    if (out.size() < 40) {
        run.clear();
        for (size_t i = 0; i < data.size(); i++) {
            unsigned char c = data[i];
            if ((c >= 32 && c <= 126) || c == '\r' || c == '\n' || c == '\t') {
                run += (c == '\r') ? '\n' : static_cast<char>(c);
            } else {
                if (run.size() >= 8) out += run + "\n";
                run.clear();
            }
            if (out.size() > 16000) break;
        }
        if (run.size() >= 8) out += run + "\n";
    }
    return out;
}

void populateTarPreview(const vector<unsigned char>& tarData, FilePreviewService::PreviewData& res) {
    res.mode = "archive";
    res.tableHeaders = { "#", "Entry Name", "Size" };
    size_t pos = 0;
    int count = 0;

    while (pos + 512 <= tarData.size()) {
        bool allZero = true;
        for (size_t i = 0; i < 512; i++) {
            if (tarData[pos + i] != 0) { allZero = false; break; }
        }
        if (allZero) break;

        string name(reinterpret_cast<const char*>(&tarData[pos]),
                    strnlen(reinterpret_cast<const char*>(&tarData[pos]), 100));
        string sizeStr(reinterpret_cast<const char*>(&tarData[pos + 124]),
                       strnlen(reinterpret_cast<const char*>(&tarData[pos + 124]), 12));
        uint64_t entrySize = sizeStr.empty() ? 0 : strtoull(sizeStr.c_str(), nullptr, 8);

        count++;
        res.tableRows.push_back({ to_string(count), name, formatBytes(static_cast<size_t>(entrySize)) });
        size_t blocks = static_cast<size_t>((entrySize + 511) / 512);
        pos += 512 + blocks * 512;
    }
}

void extractPdfTextTokens(const string& streamText, string& outText) {
    for (size_t i = 0; i < streamText.size(); i++) {
        if (streamText[i] == '(') {
            string token;
            i++;
            int parenDepth = 1;
            while (i < streamText.size() && parenDepth > 0) {
                char c = streamText[i];
                if (c == '\\' && i + 1 < streamText.size()) {
                    char next = streamText[i + 1];
                    if (next == 'n') token += '\n';
                    else if (next == 'r') token += '\r';
                    else if (next == 't') token += '\t';
                    else token += next;
                    i += 2;
                    continue;
                }
                if (c == '(') parenDepth++;
                else if (c == ')') {
                    parenDepth--;
                    if (parenDepth == 0) break;
                }
                token += c;
                i++;
            }
            size_t look = i + 1;
            while (look < streamText.size() && look < i + 8 &&
                   isspace(static_cast<unsigned char>(streamText[look]))) {
                look++;
            }
            if (look + 1 < streamText.size() &&
                (streamText.compare(look, 2, "Tj") == 0 ||
                 streamText.compare(look, 2, "TJ") == 0 ||
                 streamText[look] == '\'')) {
                outText += token;
                if (streamText.compare(look, 2, "Tj") == 0) outText += ' ';
            }
        }
    }
}

string extractPdfPreviewText(const vector<unsigned char>& data) {
    string raw(reinterpret_cast<const char*>(data.data()), data.size());
    string extracted;
    size_t streamPos = 0;

    while ((streamPos = raw.find("stream", streamPos)) != string::npos) {
        size_t headerCheck = (streamPos > 160) ? (streamPos - 160) : 0;
        string dictSnippet = raw.substr(headerCheck, streamPos - headerCheck);
        bool isFlate = (dictSnippet.find("/FlateDecode") != string::npos);

        size_t dataStart = streamPos + 6;
        if (dataStart < raw.size() && raw[dataStart] == '\r') dataStart++;
        if (dataStart < raw.size() && raw[dataStart] == '\n') dataStart++;

        size_t dataEnd = raw.find("endstream", dataStart);
        if (dataEnd == string::npos) break;

        if (isFlate && dataEnd > dataStart) {
            vector<unsigned char> inflated;
            if (inflateRawBuffer(reinterpret_cast<const unsigned char*>(&raw[dataStart]),
                                 dataEnd - dataStart, MAX_WBITS, inflated)) {
                string dec(reinterpret_cast<const char*>(inflated.data()), inflated.size());
                if (dec.find("BT") != string::npos && dec.find("ET") != string::npos) {
                    extractPdfTextTokens(dec, extracted);
                    extracted += "\n";
                }
            }
        }
        streamPos = dataEnd + 9;
        if (extracted.size() > 16000) break;
    }
    return extracted;
}

} // namespace

FilePreviewService::PreviewData FilePreviewService::buildPreview(
    const string& originalFilename,
    const vector<unsigned char>& plainData) {

    PreviewData res;
    string ext = FileTypeManager::getExtension(originalFilename);
    string group = FileTypeManager::getTypeGroup(originalFilename);

    res.details.push_back({ "Filename", originalFilename });
    res.details.push_back({ "Category Group", group });
    res.details.push_back({ "Extension", ext });
    res.details.push_back({ "Size", formatBytes(plainData.size()) });

    // Plain text / Markdown / SVG
    if (ext == ".txt" || ext == ".md" || ext == ".svg") {
        res.mode = "text";
        res.textContent = decodeTextBytes(plainData);
        return res;
    }

    // Rich Text Format
    if (ext == ".rtf") {
        res.mode = "text";
        res.textContent = extractPlainTextFromRtf(plainData);
        return res;
    }

    // CSV Spreadsheet
    if (ext == ".csv") {
        res.mode = "csv";
        string content = decodeTextBytes(plainData);
        istringstream stream(content);
        string line;
        vector<vector<string>> allRows;
        while (getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) allRows.push_back(parseCsvRow(line));
        }
        if (!allRows.empty()) {
            res.tableHeaders = allRows[0];
            size_t cap = min(allRows.size(), static_cast<size_t>(201));
            for (size_t i = 1; i < cap; i++) {
                res.tableRows.push_back(allRows[i]);
            }
            if (allRows.size() > cap) {
                res.note = "Showing first 200 rows of " + to_string(allRows.size() - 1) + ".";
            }
        }
        return res;
    }

    // Browser-native media / PDF previews
    if (group == "Images") {
        res.mode = "image";
        return res;
    }
    if (ext == ".pdf") {
        res.mode = "pdf";
        res.textContent = extractPdfPreviewText(plainData);
        return res;
    }
    if (group == "Audio") {
        res.mode = "audio";
        if (ext == ".wav" && plainData.size() >= 44 &&
            memcmp(plainData.data(), "RIFF", 4) == 0) {
            res.details.push_back({ "Channels", to_string(readLE16(&plainData[22])) });
            res.details.push_back({ "Sample Rate", to_string(readLE32(&plainData[24])) + " Hz" });
            res.details.push_back({ "Bit Depth", to_string(readLE16(&plainData[34])) + " bit" });
        } else if (ext == ".flac" && plainData.size() >= 42 &&
                   memcmp(plainData.data(), "fLaC", 4) == 0) {
            uint32_t info = readBE32(&plainData[18]);
            res.details.push_back({ "Sample Rate", to_string((info >> 12) & 0xFFFFF) + " Hz" });
            res.details.push_back({ "Channels", to_string(((info >> 9) & 0x07) + 1) });
        }
        return res;
    }
    if (group == "Video") {
        res.mode = "video";
        return res;
    }

    // Office Open XML, OpenDocument & ZIP
    if (ext == ".zip" || ext == ".docx" || ext == ".xlsx" || ext == ".pptx" ||
        ext == ".odt" || ext == ".ods" || ext == ".odp") {
        vector<ZipEntry> entries;
        if (parseZipEntries(plainData, entries)) {
            if (ext == ".docx") {
                for (const auto& e : entries) {
                    if (e.filename == "word/document.xml") {
                        vector<unsigned char> xml;
                        if (extractZipEntry(plainData, e, xml)) {
                            res.mode = "text";
                            res.textContent = extractTextFromXml(
                                string(reinterpret_cast<const char*>(xml.data()), xml.size()));
                            return res;
                        }
                    }
                }
            } else if (ext == ".odt" || ext == ".ods" || ext == ".odp") {
                for (const auto& e : entries) {
                    if (e.filename == "content.xml") {
                        vector<unsigned char> xml;
                        if (extractZipEntry(plainData, e, xml)) {
                            res.mode = "text";
                            res.textContent = extractTextFromXml(
                                string(reinterpret_cast<const char*>(xml.data()), xml.size()));
                            return res;
                        }
                    }
                }
            } else if (ext == ".pptx") {
                vector<const ZipEntry*> slides;
                for (const auto& e : entries) {
                    if (e.filename.rfind("ppt/slides/slide", 0) == 0 &&
                        e.filename.size() > 4 &&
                        e.filename.substr(e.filename.size() - 4) == ".xml") {
                        slides.push_back(&e);
                    }
                }
                if (!slides.empty()) {
                    sort(slides.begin(), slides.end(), [](const ZipEntry* a, const ZipEntry* b) {
                        return a->filename < b->filename;
                    });
                    string text;
                    for (size_t i = 0; i < slides.size(); i++) {
                        vector<unsigned char> xml;
                        if (extractZipEntry(plainData, *slides[i], xml)) {
                            text += "--- Slide " + to_string(i + 1) + " ---\n";
                            text += extractTextFromXml(
                                string(reinterpret_cast<const char*>(xml.data()), xml.size())) + "\n";
                        }
                    }
                    res.mode = "text";
                    res.textContent = text;
                    return res;
                }
            } else if (ext == ".xlsx") {
                if (buildXlsxTable(plainData, entries, res)) {
                    return res;
                }
            }

            // Default / .zip entry table
            res.mode = "archive";
            res.tableHeaders = { "#", "Entry Path", "Original Size", "Compressed" };
            for (size_t i = 0; i < entries.size(); i++) {
                res.tableRows.push_back({
                    to_string(i + 1),
                    entries[i].filename,
                    formatBytes(entries[i].uncompressedSize),
                    formatBytes(entries[i].compressedSize)
                });
            }
            return res;
        }
    }

    // Legacy binary Microsoft Office (.doc, .xls, .ppt)
    if (ext == ".doc" || ext == ".xls" || ext == ".ppt") {
        string extracted = extractBinaryOfficeText(plainData);
        if (!extracted.empty()) {
            res.mode = "text";
            res.textContent = extracted;
            res.note = "Extracted readable text from legacy " + ext + " binary format.";
            return res;
        }
    }

    // TAR / GZ
    if (ext == ".tar") {
        populateTarPreview(plainData, res);
        return res;
    }
    if (ext == ".gz") {
        vector<unsigned char> decompressed;
        if (inflateRawBuffer(plainData.data(), plainData.size(), 16 + MAX_WBITS, decompressed)) {
            if (decompressed.size() >= 265 && memcmp(&decompressed[257], "ustar", 5) == 0) {
                populateTarPreview(decompressed, res);
            } else {
                res.mode = "text";
                res.textContent = decodeTextBytes(decompressed);
            }
            return res;
        }
    }

    // Fallback for binary archives (.rar, .7z)
    res.mode = "summary";
    res.note = "Compressed " + ext + " archive. Use Export or Restore to extract it with an archive tool.";
    return res;
}
