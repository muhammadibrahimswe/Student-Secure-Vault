// ============================================================
// CategoryManager.cpp — Pure logic category storage
// ============================================================

#include "CategoryManager.h"
#include <filesystem>
#include <fstream>

using namespace std;
namespace fs = std::filesystem;

CategoryManager::CategoryManager() {
    categoriesFilePath = "";
}

CategoryManager::CategoryManager(const string& basePath) {
    categoriesFilePath = basePath + "/data/categories/categories.cat";
    fs::create_directories(basePath + "/data/categories");

    loadCategories();
    if (categories.empty()) {
        initializeDefaults();
    }
}

void CategoryManager::initializeDefaults() {
    categories.push_back("Academic");
    categories.push_back("Assignments");
    categories.push_back("Projects");
    categories.push_back("Certificates");
    categories.push_back("Internship");
    categories.push_back("Career");
    categories.push_back("Personal");
    saveCategories();
}

void CategoryManager::loadCategories() {
    categories.clear();
    ifstream inFile(categoriesFilePath);
    if (inFile.is_open()) {
        string line;
        while (getline(inFile, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!line.empty()) {
                categories.push_back(line);
            }
        }
        inFile.close();
    }
}

void CategoryManager::saveCategories() {
    ofstream outFile(categoriesFilePath, ios::trunc);
    if (outFile.is_open()) {
        for (size_t i = 0; i < categories.size(); i++) {
            outFile << categories[i] << "\n";
        }
        outFile.close();
    }
}

bool CategoryManager::addCategory(const string& category, string& outMessage) {
    if (category.empty()) {
        outMessage = "Category name cannot be empty.";
        return false;
    }
    if (categoryExists(category)) {
        outMessage = "Category '" + category + "' already exists.";
        return false;
    }

    categories.push_back(category);
    saveCategories();
    outMessage = "Category '" + category + "' added successfully.";
    return true;
}

bool CategoryManager::removeCategory(const string& category, string& outMessage) {
    for (size_t i = 0; i < categories.size(); i++) {
        if (categories[i] == category) {
            categories.erase(categories.begin() + static_cast<ptrdiff_t>(i));
            saveCategories();
            outMessage = "Category '" + category + "' removed successfully.";
            return true;
        }
    }
    outMessage = "Category '" + category + "' not found.";
    return false;
}

vector<string> CategoryManager::getAllCategories() const {
    return categories;
}

bool CategoryManager::categoryExists(const string& category) const {
    for (size_t i = 0; i < categories.size(); i++) {
        if (categories[i] == category) {
            return true;
        }
    }
    return false;
}

int CategoryManager::getCategoryCount() const {
    return static_cast<int>(categories.size());
}
