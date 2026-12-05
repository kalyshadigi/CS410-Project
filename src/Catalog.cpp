#include "Catalog.h"
#include <iostream>

#include "Book.h"
#include "Audiobook.h"
#include "Game.h"

/**
 * things to update: 
 * - std::unordered_map<int, std::unique_ptr<Item>> items instead
 * - search only returns 3 items - refactor to allow for more/less/scroll
 * - find better way to remove item
 * - figure out how to handle multiple copies
 * - make sure no patron has item before its removed(/alter their account to reflect change)
 */

std::vector<Item *> Catalog::searchForItem(std::string input) {
    std::vector<Item*> output;
    for (auto& pair : items){
        if (output.size() < 3 && pair.second->matchesSearch(input)) {
            output.push_back(pair.second);
        }
    }
    return output;
}

bool Catalog::isValidItemId(int id) {
    return items.count(id);
}

Item* Catalog::getItem(int id) {
    return items[id];
}

void Catalog::search() {
    std::string input;
    std::vector<Item *> outputs;
    std::string name;

    std::cout << "========= SEARCH CATALOG =========" << std::endl;
    std::cout << "Enter search keyword: ";
    std::getline(std::cin, input);
    std::cout << std::endl;
    
    outputs = searchForItem(input);
    if (outputs.empty()){
        std::cout << "No matching item could be found." << std::endl;
        return;
    }
    for(int i = 0; i < outputs.size(); i++){
        std::cout << (i+1) << ". " << outputs[i]->display_short_name() << std::endl;
    }

    std::cout << "Enter an integer if you would like more information on an item: ";
    std::getline(std::cin, input);
    std::cout << std::endl;

    //given that searchForItem only returns top 3 (temp)
    if (input == "1" || input == "2" || input == "3"){ 
        if (stoi(input) <= outputs.size())
            std::cout << outputs[stoi(input)-1]->display_item() << std::endl;
    }

    // else just exits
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

    Item* item;

    if (response == "1"){
        item = new Book();
    } else if (response == "2"){
        item = new Audiobook();
    } else {
        item = new Game();
    }

    item->create_item();
    //items[nextIndex] = item;
    //nextIndex++;
    addItemToCatalog(item);

    std::cout << "Success! Added " << item->display_short_name() << std::endl;
}

void Catalog::removeItem() {
    int itemId;
    std::cout << "========== REMOVE ITEM ===========" << std::endl;
    displayEverything();
    
    std::cout << "Enter item id: ";
    std::cin >> itemId;
    std::cout << std::endl;

    auto it = items.find(itemId);
    
    if (it == items.end()){
        std::cout << itemId << " does not exist; exiting." << std::endl;
        return;
    }
    for (Patron* patron : patrons) {
        if (patron != nullptr) {
            patron->removeBorrowedItem(itemId);
            patron->removeHoldItem(itemId);
        }
    }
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
        // Replace existing item with the same ID cleanly before inserting
        delete items[idKey];
    }

    items[idKey] = item;

    // Advance nextIndex past any numeric ID prefix so manual addItem() won't collide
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
            item = new Book(
                id,
                cols[1],                      // ISBN
                cols[2],                      // title 
                cols[3],                      // author
                cols[4],                      // format
                cols[5],                      // genre
                cols[6],                      // series
                parseIntOrDefault(cols[7], 0), // volume
                parseIntOrDefault(cols[8], 0)  // pages
            );
        } else if (itemType == "audiobooks" || itemType == "audiobook") {
            // Columns: ID,title,author,narrator,genres,series,volume,lengthMinutes
            if (cols.size() < 8) {
                std::cerr << "Skipping malformed audiobook row: " << cleanedLine << std::endl;
                continue;
            }
            item = new Audiobook(
                id,
                cols[1],                      // title
                cols[2],                      // author
                cols[3],                      // narrator
                cols[4],                      // genres
                cols[5],                      // series
                parseIntOrDefault(cols[6], 0), // volume
                parseIntOrDefault(cols[7], 0)  // lengthMinutes
            );
        } else if (itemType == "games" || itemType == "game") {
            // Columns: ID,title,developer,platform,rating,genre,releaseYear
            if (cols.size() < 7) {
                std::cerr << "Skipping malformed game row: " << cleanedLine << std::endl;
                continue;
            }
            item = new Game(
                id,
                cols[1],                      // title
                cols[2],                      // developer
                cols[3],                      // platform
                cols[4],                      // rating
                cols[5],                      // genre
                parseIntOrDefault(cols[6], 0)  // releaseYear
            );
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