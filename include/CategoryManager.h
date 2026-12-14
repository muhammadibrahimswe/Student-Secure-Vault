#pragma once
// ================================================================
// CategoryManager.h — Pure logic manager for file categories
//
// OOP Concept: ENCAPSULATION
// Manages categories in memory and persists them to disk with
// zero UI/console code.
// ================================================================

#include <string>
#include <vector>

class CategoryManager {
private:
    std::vector<std::string> categories;
    std::string categoriesFilePath;

    void loadCategories();
    void saveCategories();
    void initializeDefaults();
    bool categoryExists(const std::string& category) const;

public:
    CategoryManager();
    CategoryManager(const std::string& basePath);

    bool addCategory(const std::string& category, std::string& outMessage);
    bool removeCategory(const std::string& category, std::string& outMessage);
    std::vector<std::string> getAllCategories() const;
    int getCategoryCount() const;
};
