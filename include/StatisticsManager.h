#pragma once
// ================================================================
// StatisticsManager.h — Pure logic vault statistics calculator
//
// OOP Concept: STATIC UTILITY METHOD
// Computes vault summary metrics without touching UI or formatting.
// ================================================================

#include <string>
#include <cstddef>

class Vault;

class StatisticsManager {
public:
    struct VaultStats {
        int totalFiles;
        size_t totalStorageBytes;
        std::string mostUsedCategory;
        int categoryCount;
    };

    static VaultStats computeStatistics(Vault& vault);
};
