#include "Catalog.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

#include "Book.h"
#include "Audiobook.h"
#include "Game.h"
#include "Patron.h"
#include "IdUtils.h"
#include "csv.h"

namespace {

// ---- CSV helpers (from the Updates branch) ----
std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && ids::isSpaceChar(s[start])) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && ids::isSpaceChar(s[end - 1])) {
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

} // namespace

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
    Item* byId = getItem(input);                 // "10001" or "10001-2" finds that title
    if (byId != nullptr) output.push_back(byId);
    for (auto& pair : items){
        if (pair.second != byId && pair.second->matchesSearch(input)) {
            output.push_back(pair.second);
        }
    }
    // unordered_map order is arbitrary; list results by ID so they come out the same every time
    std::sort(output.begin(), output.end(),
              [](const Item* a, const Item* b) { return a->getId() < b->getId(); });
    return output;
}

bool Catalog::isValidItemId(int id) {
    return items.count(id);
}

Item* Catalog::getItem(int id) {
    auto it = items.find(id);
    return it == items.end() ? nullptr : it->second;
}

int Catalog::nextIdFor(int prefix) const{
    int low = 0, high = 0;
    if(!ids::rangeFor(prefix, low, high)) return 0;
    int largest = low - 1;
    for(const auto& pair : items){
        if(pair.first >= low && pair.first <= high && pair.first > largest) largest = pair.first;
    }
    return largest == high ? 0 : largest + 1;
}

int Catalog::gameSerialForTitle(const std::string& title) const {
    std::string key = ids::normalizeTitle(title);
    for (const auto& pair : items) {
        if (ids::isGameId(pair.first) && ids::normalizeTitle(pair.second->getTitle()) == key) {
            return ids::gameSerial(pair.first);
        }
    }
    return 0;
}

std::string Catalog::gameTitleForSerial(int serial) const {
    for (const auto& pair : items) {
        if (ids::isGameId(pair.first) && ids::gameSerial(pair.first) == serial) {
            return pair.second->getTitle();
        }
    }
    return "";
}

int Catalog::nextGameSerial() const {
    int largest = 0;
    for (const auto& pair : items) {
        if (ids::isGameId(pair.first) && ids::gameSerial(pair.first) > largest) {
            largest = ids::gameSerial(pair.first);
        }
    }
    return largest >= 999 ? 0 : largest + 1;
}

int Catalog::addItemToCatalog(Item* item){
    int id = 0;
    int prefix = item->idPrefix();
    if (prefix >= 31 && prefix <= 38) {          // game: serial follows the title across platforms
        int serial = gameSerialForTitle(item->getTitle());
        if (serial == 0) serial = nextGameSerial();
        if (serial != 0) id = ids::makeGameId(prefix - 30, serial);
    } else {
        id = nextIdFor(prefix);
    }
     if(id == 0){
         delete item;
         return 0;
     }
    if (Item* existing = getItem(id)) {          // same game already on this platform: add a copy
        delete item;
        existing->addCopy();
        return id;
    }
    if(id == 0){
        delete item;
        return 0;
    }
    item->setId(id);
    item->addCopy();
    items[id] = item;
    return id;
}

int Catalog::addCopy(int id, int today){
    Item* item = getItem(id);
    if(item == nullptr) return 0;
    int copyNum = item->addCopy();
    item->refreshEligibility(today);
    return copyNum;
}

Catalog::RemoveResult Catalog::removeCopy(const std::string& copyIdText, int today, bool force){
    auto parsed = ids::parseCopyId(copyIdText);
    if(!parsed) return RemoveResult::InvalidId;
    Item* item = getItem(parsed->base);
    Copy* copy = item ? item->findCopy(parsed->copy) : nullptr;
    if(copy == nullptr) return RemoveResult::NoSuchCopy;

    if(copy->status == CopyStatus::CHECKED_OUT){
        if(!force) return RemoveResult::CheckedOut;
        if(copy->borrower != nullptr){
            copy->borrower->removeBorrowedItem(ids::formatCopyId(parsed->base, parsed->copy));
        }
    }
    if(item->copyCount() == 1 && item->hasHolds() && !force){
        return RemoveResult::NeedsConfirm;
    }

    item->eraseCopy(parsed->copy);
    if(item->copyCount() > 0){
        item->refreshEligibility(today);
        return RemoveResult::Removed;
    }
    removeTitle(parsed->base);
    return RemoveResult::TitleRemoved;
}

void Catalog::checkout(Patron* patron, int id, int today){
    Item* item = getItem(id);
    if(item == nullptr){
        std::cout << "Item ID not found." << std::endl;
        return;
    }
    if(item->patronHasCopy(patron)){
        std::cout<<"Patron already has a copy of this item."<<std::endl;
        return;
    }
    if(!item->isEligible(patron)){
        placeHold(patron, item, today);
        return;
    }

    int copyNum = item->checkoutCopy(patron, today);
    std::string copyId = ids::formatCopyId(id, copyNum);
    patron->borrowBook(copyId, item);
    patron->removeHold(id);
    std::cout<<"Success! Checked out " << copyId << ", due day " <<item->findCopy(copyNum)->dueDay << "." <<std::endl;

}

void Catalog::placeHold(Patron* patron, Item* item, int today){
    if(item->checkHold(patron)){
        std::cout<<"This item is already on hold for patron." << std::endl;
        return;
    }
    std::cout<<"This item is currently unavailable for checkout."<<std::endl;
    item->addHold(patron);
    patron->addHold(item->getId(), item);
    int position = item->queuePosition(patron);
    std::cout<<"You have been added to the hold queue at position " << position +1;
    int wait = item->estimateWait(position, today);
    if(wait>=0) std::cout<<", estimated wait "<<wait<<" days";
    std::cout<<"."<<std::endl;
    item->refreshEligibility(today);
}

bool Catalog::returnCopy(Patron* patron, const std::string& copyIdText, int today){
    auto parsed = ids::parseCopyId(copyIdText);
    if(!parsed){
        std::cout << "Invalid Id. Use a copy ID like 10001-2." << std::endl;
        return false;
    }
    std::string key = ids::formatCopyId(parsed->base, parsed->copy);
    if(!patron->hasBorrowed(key)){
        std::cout<<"You do not have that copy."<<std::endl;
        return false;
    }
    patron->removeBorrowedItem(key);
    Item* item = getItem(parsed->base);
    int daysLate = 0;
    if(item != nullptr){
        Copy* copy = item->findCopy(parsed->copy);
        if(copy != nullptr) daysLate = today - copy->dueDay;   // read before returnCopy resets dueDay
        item->returnCopy(parsed->copy, today);
    }
     std::cout<<"Success! returned " <<key<<"."<<std::endl;
    if(daysLate > 0){
        patron->addLateFee(daysLate);
        std::cout<<"Returned "<<daysLate<<" day(s) late. Late fee added: $"
                 <<daysLate * Patron::LATE_FEE_PER_DAY<<std::endl;
    }
    return true;
}

bool Catalog::removeTitle(int id){
    if (!isValidItemId(id)) return false;
    Patron* p = items[id]->nextHold();
    while (p != nullptr){
       p->removeHold(id);
       p = items[id]->nextHold();
    }
 
    delete items[id];
    items.erase(id);
 
    return true;
}

void Catalog::search(const Patron* patron, int today) {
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
        std::cout << (i+1) << ". [" << outputs[i]->getId()<<"] "<<outputs[i]->display_short_name(patron)<<" ("<<outputs[i]->availabilityText(today)<<")"<<std::endl;
    }
    std::cout << "Enter an integer if you would like more information on an item: ";
    std::getline(std::cin, input);
    std::cout << std::endl;

    if (ids::allDigits(input)) {
        size_t choice = std::stoul(input);
        if (choice >= 1 && choice <= outputs.size())
            std::cout << outputs[choice-1]->display_item() << std::endl;
    }
    // else just exits
}


void Catalog::addItem(int today) {
    std::string response;
    std::cout << "============ ADD ITEM ============" << std::endl;
    std::cout << "1) Add Book" << std::endl;
    std::cout << "2) Add Audiobook" << std::endl;
    std::cout << "3) Add Game" << std::endl;
    std::cout << "4) Add Copy of Existing Item"<<std::endl;
    std::cout << "5) EXIT" << std::endl;
    std::cout << "==================================" << std::endl;
    std::cout << "Enter an integer: ";
    getline(std::cin, response);
    std::cout << std::endl;

    if(response == "4"){
        std::cout << "Enter item ID (e.g. 10001): ";
        getline(std::cin >> std::ws, response);
        auto id = ids::parseBaseId(response);
        int copyNum = id ? addCopy(*id, today) : 0;
        if(copyNum == 0){
            std::cout << "No such item."<<std::endl;
            return;
        }
        std::cout << "Success! Added copy " << ids::formatCopyId(*id, copyNum) <<std::endl;
        if (!saveAllCatalogCsvs()) std::cout << "Warning: the change was not saved to disk." << std::endl;
        return;
    }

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
    std::string name = item->display_short_name();
    int id = addItemToCatalog(item);
    if(id == 0){
        std::cout << "No IDs left for this item type." << std::endl;
        return;
    }

    Item* added = getItem(id);
    added->refreshEligibility(today);            // matters if it became an extra copy of an existing game
    std::cout << "Success! Added " << name << " as "
              << ids::formatCopyId(id, added->getCopies().back().copyNum) << std::endl;
    if (!saveAllCatalogCsvs()) std::cout << "Warning: the change was not saved to disk." << std::endl;
}

void Catalog::removeItem(int today) {
    std::string itemId;
    std::cout << "========== REMOVE ITEM ===========" << std::endl;
    displayEverything(today);
    
    std::cout << "Enter item id (e.g. 10001-2): ";
    std::cin >> itemId;
    std::cout << std::endl;
    
    RemoveResult result = removeCopy(itemId, today);
    if (result == RemoveResult::NeedsConfirm){
        std::string answer;
        std::cout << "This is the last copy, but people are waiting for it. Remove anyway? (y/n)";
        std::cin >> answer;
        std::cout << std::endl;
        if(answer != "y" && answer != "Y") return;
        result = removeCopy(itemId, today, true);
    }

    if(result == RemoveResult::CheckedOut){
        std::cout << itemId << " is checked out; exiting." << std::endl;
        return;
    }

    if(result != RemoveResult::Removed && result != RemoveResult::TitleRemoved){
        std::cout << itemId << " does not exist; Exiting." << std::endl;
        return;
    }

    std::cout << "Success! Removed Item #" << itemId << std::endl;
    bool saved = saveAllCatalogCsvs();

    if(result == RemoveResult::TitleRemoved){
        std::cout << "That was the last copy, so the title was removed." << std::endl;
    }
    
    if (!saved) std::cout << "Warning: the change was not saved to disk." << std::endl;

}

void Catalog::displayEverything(int today) {
    std::cout << "========= CATALOG START ==========" << std::endl;

    for (auto& pair : items){
        std::cout << pair.first << ". " << pair.second->display_short_name() 
        << " (" << pair.second->availabilityText(today) << ")" << std::endl;
        for(const Copy& c : pair.second->getCopies()){
            std::cout << " " << ids::formatCopyId(pair.first, c.copyNum) << " " << (c.status == CopyStatus::AVAILABLE ? "Available" : "Checked Out") << std::endl;
        }
    }

    std::cout << "========== CATALOG END ===========" << std::endl;
}

// ---------------- text IDs ("10001" or "10001-2") ----------------

Item* Catalog::getItem(const std::string& id) {
    auto parsed = ids::parseAnyId(id);
    if (!parsed) return nullptr;
    Item* item = getItem(parsed->base);
    if (item == nullptr) return nullptr;
    if (parsed->copy != 0 && item->findCopy(parsed->copy) == nullptr) return nullptr;
    return item;
}

bool Catalog::isValidItemId(const std::string& id) {
    return getItem(id) != nullptr;
}

std::string Catalog::addItemToCatalog(Item* item, const std::string& explicitId) {
    if (item == nullptr) {
        return "";
    }
    auto parsed = ids::parseAnyId(explicitId);
    if (!parsed) {
        std::cerr << "Bad item ID '" << explicitId << "'" << std::endl;
        delete item;
        return "";
    }
    if (item->idPrefix() != 0 && ids::prefixOf(parsed->base) != item->idPrefix()) {
        std::cerr << "Item ID " << explicitId << " does not match the item type/platform" << std::endl;
        delete item;
        return "";
    }
    if (ids::isGameId(parsed->base)) {           // a game's serial must always mean the same title
        int serial = ids::gameSerial(parsed->base);
        std::string owner = gameTitleForSerial(serial);
        int titleSerial = gameSerialForTitle(item->getTitle());
        if ((!owner.empty() && ids::normalizeTitle(owner) != ids::normalizeTitle(item->getTitle()))
            || (titleSerial != 0 && titleSerial != serial)) {
            std::cerr << "Game ID " << explicitId << " (" << item->getTitle()
                      << ") conflicts with another game's serial; row skipped" << std::endl;
            delete item;
            return "";
        }
    }

    Item* title = getItem(parsed->base);
    if (title == nullptr) {                      // first row for this title
        item->setId(parsed->base);
        items[parsed->base] = item;
        title = item;
    } else {                                     // another row for the same title: just a copy
        delete item;
    }

    int copyNum = parsed->copy;
    if (copyNum == 0) {
        copyNum = title->addCopy();              // "10002" with no suffix -> next copy number
    } else if (!title->addCopyWithNumber(copyNum)) {
        std::cerr << "Copy " << ids::formatCopyId(parsed->base, copyNum) << " already exists" << std::endl;
        return "";
    }
    return ids::formatCopyId(parsed->base, copyNum);
}

// ---------------- CSV loading (from the Updates branch) ----------------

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
                cols[1],                       // ISBN
                cols[2],                       // title
                cols[3],                       // author
                cols[4],                       // format
                cols[5],                       // genre
                cols[6],                       // series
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
                cols[1],                       // title
                cols[2],                       // author
                cols[3],                       // narrator
                cols[4],                       // genres
                cols[5],                       // series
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
                cols[1],                       // title
                cols[2],                       // developer
                cols[3],                       // platform
                cols[4],                       // rating
                cols[5],                       // genre
                parseIntOrDefault(cols[6], 0)  // releaseYear
            );
        } else {
            std::cerr << "Unknown itemType '" << itemType << "' for file " << filepath << std::endl;
            return;
        }

        addItemToCatalog(item, id);              // rows with the same base ID become copies
    }
}

void Catalog::loadAllCatalogCsvs(const std::string& baseDir) {
    dataDir = baseDir;                           // remember where to save back to
    loadFromCsv(baseDir + "/Books.csv", "books");
    loadFromCsv(baseDir + "/Audiobooks.csv", "audiobooks");
    loadFromCsv(baseDir + "/Game.csv", "games");
    catalogLoaded = true;
}

// ---------------- saving (one row per copy) ----------------

bool Catalog::saveAllCatalogCsvs(const std::string& baseDir) const {
    if (!catalogLoaded) {
        std::cerr << "Catalog has not been loaded; skipping save to prevent overwriting." << std::endl;
        return false;
    }
    const std::string dir = baseDir.empty() ? dataDir : baseDir;

    // unordered_map order is arbitrary; sort by ID so the files don't reshuffle on every save
    std::vector<std::pair<int, Item*>> sorted(items.begin(), items.end());
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    csv::Rows books, audiobooks, games;
    for (const auto& [id, item] : sorted) {
        for (const Copy& copy : item->getCopies()) {
            std::string copyId = ids::formatCopyId(id, copy.copyNum);
            if (auto* b = dynamic_cast<const Book*>(item)) {
                books.push_back({copyId, b->isbn, b->title, b->author, b->format, b->genre,
                                 b->series, std::to_string(b->volume), std::to_string(b->pages)});
            } else if (auto* a = dynamic_cast<const Audiobook*>(item)) {
                audiobooks.push_back({copyId, a->title, a->author, a->narrator, a->genres,
                                      a->series, std::to_string(a->volume), std::to_string(a->duration)});
            } else if (auto* g = dynamic_cast<const Game*>(item)) {
                games.push_back({copyId, g->title, g->developer, g->platform, g->rating,
                                 g->genre, std::to_string(g->releaseYear)});
            }
        }
    }

    try {
        csv::writeFile(dir + "/Books.csv",
                       "ID,ISBN,title,author,format,genre,series,volume,pages", books);
        csv::writeFile(dir + "/Audiobooks.csv",
                       "ID,title,author,narrator,genre,series,volume,lengthMinutes", audiobooks);
        csv::writeFile(dir + "/Game.csv",
                       "ID,title,developer,platform,rating,genre,releaseYear", games);
    } catch (const std::exception& e) {
        std::cerr << "Could not save catalog: " << e.what() << std::endl;
        return false;
    }
    return true;
}

// ---------------- missed pickups ----------------

void Catalog::processExpiredHolds(int today) {
    for (auto& pair : items) {
        Item* item = pair.second;
        for (Patron* p : item->expireHolds(today)) {
            std::cout << "[Notice] " << p->getUserName() << " missed pickup for "
                      << item->getTitle() << "; hold removed." << std::endl;
            p->removeHold(pair.first);
        }
    }
}