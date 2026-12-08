#include "Catalog.h"
#include <iostream>

#include "Book.h"
#include "Audiobook.h"
#include "Game.h"
#include "Patron.h"
#include "IdUtils.h"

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

int Catalog::addItemToCatalog(Item* item){
    int id = nextIdFor(item->idPrefix());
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
    if(item != nullptr) item->returnCopy(parsed->copy, today);
    std::cout<<"Success! returned " <<key<<"."<<std::endl;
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

    //given that searchForItem only returns top 3 (temp)
    if (input == "1" || input == "2" || input == "3"){ 
        if (stoi(input) <= outputs.size())
            std::cout << outputs[stoi(input)-1]->display_item() << std::endl;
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

    std::cout << "Success! Added " << name << " as " << ids::formatCopyId(id, 1) << std::endl;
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

    if(result == RemoveResult::TitleRemoved){
        std::cout << "That was the last copy, so the title was removed." << std::endl;
    }
    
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