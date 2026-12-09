#include "Catalog.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

#include "Book.h"
#include "Audiobook.h"
#include "Game.h"
#include "Patron.h"

/**
 * things to update: 
 * - std::unordered_map<int, std::unique_ptr<Item>> items instead
 * - search only returns 3 items - refactor to allow for more/less/scroll
 * - find better way to remove item
 * - figure out how to handle multiple copies
 * - make sure no patron has item before its removed(/alter their account to reflect change)
 */

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::stringstream ss(line);
    std::string cell;
    while (std::getline(ss, cell, ',')) {
        if (!cell.empty() && cell.back() == '\r') {
            cell.pop_back();
        }
        fields.push_back(trim(cell));
    }
    if (!line.empty() && line.back() == ',') {
        fields.push_back("");
    }
    return fields;
}

int parseIntOrDefault(const std::string& value, int fallback = 0) {
    if (value.empty()) {
        return fallback;
    }
    try {
        size_t idx = 0;
        int parsed = std::stoi(value, &idx);
        if (idx == 0) {
            return fallback;
        }
        return parsed;
    } catch (...) {
        return fallback;
    }
}

std::vector<Item *> Catalog::searchForItem(std::string input) {
    std::vector<Item*> output;
    for (auto& pair : items){
        if (pair.second->matchesSearch(input)) {
            output.push_back(pair.second);
        }
    }
    return output;
}

bool Catalog::isValidItemId(const std::string& id) {
    return items.count(id);
}

Item* Catalog::getItem(const std::string& id) {
    auto it = items.find(id);
    return (it != items.end()) ? it->second : nullptr;
}

void Catalog::removeItem(std::string& id) {
    if (!isValidItemId(id)) {
        return;
    }

    int currentDay = 0;
    Patron* p = items[id]->nextHold(currentDay);
    while (p != nullptr) {
        try {
            p->removeHold(std::stoi(id));
        } catch (...) {
        }
        p = items[id]->nextHold(currentDay);
    }

    delete items[id];
    items.erase(id);
}

void Catalog::search(const Patron* patron) {
    std::string input;
    std::vector<Item *> outputs;

    std::cout << "========= SEARCH CATALOG =========" << std::endl;
    std::cout << "Enter search keyword: ";
    std::getline(std::cin, input);
    std::cout << std::endl;
    
    outputs = searchForItem(input);
    if (outputs.empty()){
        std::cout << "No matching item could be found." << std::endl;
        return;
    }
    for (size_t i = 0; i < outputs.size(); i++) {
        std::cout << (i + 1) << ". " << outputs[i]->display_short_name(patron) << std::endl;
    }

    std::cout << "Enter an integer if you would like more information on an item: ";
    int select = 0;
    std::cin >> select;
    std::cin.ignore();
    std::cout << std::endl;

    if (select >= 1 && select <= static_cast<int>(outputs.size())) {
        std::cout << outputs[select - 1]->display_item() << std::endl;
    }
}

void Catalog::addItem() {
    std::string response;
    std::cout << "============ ADD ITEM ============" << std::endl;
    std::cout << "1) Add Book" << std::endl;
    std::cout << "2) Add Audiobook" << std::endl;
    std::cout << "3) Add Game" << std::endl;
    std::cout << "4) EXIT" << std::endl;
    std::cout << "==================================" << std::endl;
    std::cout << "Enter an integer: ";
    getline(std::cin, response);
    std::cout << std::endl;

    if (response != "1" && response != "2" && response != "3"){
        std::cout << "Exiting" << std::endl;
        return;
    }

    Item* item = nullptr;

    if (response == "1"){
        item = new Book();
    } else if (response == "2"){
        item = new Audiobook();
    } else {
        item = new Game();
    }

    item->create_item();
    addItemToCatalog(item);

    std::cout << "Success! Added " << item->display_short_name() << std::endl;
}

void Catalog::removeItem() {
    std::string itemId;
    std::cout << "========== REMOVE ITEM ===========" << std::endl;
    displayEverything();
    
    std::cout << "Enter item id: ";
    std::getline(std::cin >> std::ws, itemId);
    std::cout << std::endl;

    auto it = items.find(itemId);
    
    if (it == items.end()){
        std::cout << itemId << " does not exist; exiting." << std::endl;
        return;
    }
    for (Patron* patron : patrons) {
        if (patron != nullptr) {
            try {
                int numericId = std::stoi(itemId);
                patron->removeBorrowedItem(numericId);
                patron->removeHold(numericId);
            } catch (...) {
            }
        }
    }
    it->second->clearHolds();
    delete it->second;
    items.erase(it);

    std::cout << "Success! Removed Item #" << itemId << std::endl;
}

void Catalog::displayEverything() {
    std::cout << "========= CATALOG START ==========" << std::endl;

    for (auto& pair : items){
        std::cout << pair.first << ". " << pair.second->display_short_name() << std::endl;
    }

    std::cout << "========== CATALOG END ===========" << std::endl;
}

void Catalog::addItemToCatalog(Item* item, const std::string& explicitId) {
    if (item == nullptr) {
        return;
    }

    std::string idKey = explicitId;
    if (idKey.empty()) {
        idKey = std::to_string(nextIndex++);
        while (items.find(idKey) != items.end()) {
            idKey = std::to_string(nextIndex++);
        }
    } else if (items.find(idKey) != items.end()) {
        delete items[idKey];
    }

    items[idKey] = item;

    int numericPrefix = parseIntOrDefault(idKey, -1);
    if (numericPrefix >= nextIndex) {
        nextIndex = numericPrefix + 1;
    }
}

void Catalog::loadFromCsv(const std::string& filepath, const std::string& itemType) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "Failed to open CSV file: " << filepath << std::endl;
        return;
    }

    std::string line;
    bool isHeader = true;

    while (std::getline(file, line)) {
        std::string cleanedLine = trim(line);
        if (cleanedLine.empty()) {
            continue;
        }
        if (isHeader) {
            isHeader = false;
            continue;
        }

        std::vector<std::string> cols = splitCsvLine(cleanedLine);
        if (cols.empty() || cols[0].empty()) {
            continue;
        }

        const std::string& id = cols[0];
        Item* item = nullptr;

        if (itemType == "books" || itemType == "book") {
            // Columns: ID,ISBN,title,author,format,genre,series,volume,pages
            if (cols.size() < 9) {
                std::cerr << "Skipping malformed book row: " << cleanedLine << std::endl;
                continue;
            }
            Book* b = new Book();
            b->isbn = cols[1];
            b->title = cols[2];
            b->author = cols[3];
            b->format = cols[4];
            b->genre = cols[5];
            b->series = cols[6];
            b->volume = parseIntOrDefault(cols[7], 0);
            b->pages = parseIntOrDefault(cols[8], 0);
            item = b;
        } else if (itemType == "audiobooks" || itemType == "audiobook") {
            // Columns: ID,title,author,narrator,genres,series,volume,lengthMinutes
            if (cols.size() < 8) {
                std::cerr << "Skipping malformed audiobook row: " << cleanedLine << std::endl;
                continue;
            }
            Audiobook* a = new Audiobook();
            a->title = cols[1];
            a->author = cols[2];
            a->narrator = cols[3];
            a->genre = cols[4];
            a->series = cols[5];
            a->volume = parseIntOrDefault(cols[6], 0);
            a->duration = parseIntOrDefault(cols[7], 0);
            item = a;
        } else if (itemType == "games" || itemType == "game") {
            // Columns: ID,title,developer,platform,rating,genre,releaseYear
            if (cols.size() < 7) {
                std::cerr << "Skipping malformed game row: " << cleanedLine << std::endl;
                continue;
            }
            Game* g = new Game();
            g->title = cols[1];
            g->developer = cols[2];
            g->platform = cols[3];
            g->rating = cols[4];
            g->genre = cols[5];
            g->releaseYear = parseIntOrDefault(cols[6], 0);
            item = g;
        } else {
            std::cerr << "Unknown itemType '" << itemType << "' for file " << filepath << std::endl;
            return;
        }

        addItemToCatalog(item, id);
    }
}

void Catalog::loadAllCatalogCsvs(const std::string& baseDir) {
    loadFromCsv(baseDir + "/Books.csv", "books");
    loadFromCsv(baseDir + "/Audiobooks.csv", "audiobooks");
    loadFromCsv(baseDir + "/Game.csv", "games");
}
