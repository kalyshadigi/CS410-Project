#include "Catalog.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <filesystem>

#include "Book.h"
#include "Audiobook.h"
#include "Game.h"
#include "Patron.h"
#include "csv.h"

/**
 * things to update: 
 * - std::unordered_map<int, std::unique_ptr<Item>> items instead
 * - search only returns 3 items - refactor to allow for more/less/scroll
 * - find better way to remove item
 * - figure out how to handle multiple copies
 * - make sure no patron has item before its removed(/alter their account to reflect change)
 */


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

void Catalog::setPatrons(const std::vector<Patron*>& patronList) {
    patrons = patronList;
}

void Catalog::addPatron(Patron* patron) {
    if (patron != nullptr) {
        patrons.push_back(patron);
    }
}

std::vector<Item *> Catalog::searchForItem(std::string input) {
    std::vector<Item*> output;
    for (auto& pair : items){
        if (pair.first == input || pair.second->matchesSearch(input)) {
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
    bool saved = saveAllCatalogCsvs(dataDir);

    std::cout << "Success! Added " << item->display_short_name() << std::endl;
    if (!saved) std::cout << "Warning: the change was not saved to disk." << std::endl;
}

void Catalog::removeItem(int id) {
    std::string itemId = std::to_string(id);
    auto it = items.find(itemId);

    if (it == items.end()) {
        std::cout << itemId << " does not exist; exiting." << std::endl;
        return;
    }

    for (Patron* patron : patrons) {
        if (patron != nullptr) {
            patron->removeBorrowedItem(id);
            patron->removeHold(id);
        }
    }

    it->second->clearHolds();
    delete it->second;
    items.erase(it);
    bool saved = saveAllCatalogCsvs(dataDir);

    std::cout << "Success! Removed Item #" << itemId << std::endl;
    if (!saved) std::cout << "Warning: the change was not saved to disk." << std::endl;
}

void Catalog::displayEverything() const {
    std::cout << "========= CATALOG START ==========" << std::endl;

    for (const auto& pair : items){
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
    const bool isBook  = (itemType == "books"      || itemType == "book");
    const bool isAudio = (itemType == "audiobooks" || itemType == "audiobook");
    const bool isGame  = (itemType == "games"      || itemType == "game");
    if (!isBook && !isAudio && !isGame) {
        std::cerr << "Unknown itemType '" << itemType << "' for file " << filepath << std::endl;
        return;
    }

    csv::Rows rows;
    if (!csv::readFile(filepath, rows)) {            // header already skipped
        std::cerr << "Failed to open CSV file: " << filepath << std::endl;
        return;
    }

    for (size_t i = 0; i < rows.size(); ++i) {
        const csv::Row& c = rows[i];
        const size_t line = i + 2;                   // header + 1-based
        if (c.empty() || c[0].empty()) continue;

        Item* item = nullptr;
        if (isBook) {
            // ID,ISBN,title,author,format,genre,series,volume,pages
            if (c.size() < 9) { std::cerr << "Skipping malformed book row " << line << std::endl; continue; }
            Book* b = new Book();
            b->isbn = c[1];  b->title = c[2];  b->author = c[3];
            b->format = c[4]; b->genre = c[5]; b->series = c[6];
            b->volume = parseIntOrDefault(c[7]);
            b->pages  = parseIntOrDefault(c[8]);
            item = b;
        } else if (isAudio) {
            // ID,title,author,narrator,,series,volume,lengthMinutes
            if (c.size() < 8) { std::cerr << "Skipping malformed audiobook row " << line << std::endl; continue; }
            Audiobook* a = new Audiobook();
            a->title = c[1];  a->author = c[2];  a->narrator = c[3];
            a->genre = c[4]; a->series = c[5];
            a->volume   = parseIntOrDefault(c[6]);
            a->duration = parseIntOrDefault(c[7]);
            item = a;
        } else {
            // ID,title,developer,platform,rating,genre,releaseYear
            if (c.size() < 7) { std::cerr << "Skipping malformed game row " << line << std::endl; continue; }
            Game* g = new Game();
            g->title = c[1];     g->developer = c[2]; g->platform = c[3];
            g->rating = c[4];    g->genre = c[5];
            g->releaseYear = parseIntOrDefault(c[6]);
            item = g;
        }
        addItemToCatalog(item, c[0]);
    }
}

void Catalog::loadAllCatalogCsvs(const std::string& baseDir) {
    dataDir = baseDir;                               // remember where to save back to
    loadFromCsv(baseDir + "/Books.csv", "books");
    loadFromCsv(baseDir + "/Audiobooks.csv", "audiobooks");
    loadFromCsv(baseDir + "/Game.csv", "games");
    catalogLoaded = true;
}

bool Catalog::saveAllCatalogCsvs(const std::string& baseDir) const {
    if (!catalogLoaded) {
        std::cerr << "Catalog has not been loaded; skipping save to prevent overwriting." << std::endl;
        return false;
    }
    // unordered_map order is arbitrary; sort so the files don't reshuffle on every save
    std::vector<std::pair<std::string, Item*>> sorted(items.begin(), items.end());
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    csv::Rows books, audiobooks, games;
    for (const auto& [id, item] : sorted) {
        if (auto* b = dynamic_cast<const Book*>(item)) {
            books.push_back({id, b->isbn, b->title, b->author, b->format, b->genre,
                             b->series, std::to_string(b->volume), std::to_string(b->pages)});
        } else if (auto* a = dynamic_cast<const Audiobook*>(item)) {
            audiobooks.push_back({id, a->title, a->author, a->narrator, a->genre,
                                  a->series, std::to_string(a->volume), std::to_string(a->duration)});
        } else if (auto* g = dynamic_cast<const Game*>(item)) {
            games.push_back({id, g->title, g->developer, g->platform, g->rating,
                             g->genre, std::to_string(g->releaseYear)});
        }
    }

    try {
        csv::writeFile(baseDir + "/Books.csv",
                       "ID,ISBN,title,author,format,genre,series,volume,pages", books);
        csv::writeFile(baseDir + "/Audiobooks.csv",
                       "ID,title,author,narrator,genre,series,volume,lengthMinutes", audiobooks);
        csv::writeFile(baseDir + "/Game.csv",
                       "ID,title,developer,platform,rating,genre,releaseYear", games);
    } catch (const std::exception& e) {
        std::cerr << "Could not save catalog: " << e.what() << std::endl;
        return false;
    }
    return true;
}
