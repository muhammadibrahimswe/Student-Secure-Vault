// ============================================================
// StatisticsManager.cpp — Pure logic vault statistics
// ============================================================

#include "StatisticsManager.h"
#include "Vault.h"

using namespace std;

StatisticsManager::VaultStats StatisticsManager::computeStatistics(Vault& vault) {
    VaultStats stats;
    stats.totalFiles        = vault.getTotalFiles();
    stats.totalStorageBytes = vault.getTotalStorageUsed();
    stats.mostUsedCategory  = vault.getMostUsedCategory();
    stats.categoryCount     = vault.getCategoryManager().getCategoryCount();
    return stats;
}
