#include "Item.h"
#include "Patron.h"
#include <algorithm>

void Item::addHold(Patron* p) {holdQueue.push_back(p); }

Patron* Item::nextHold() {
    if(holdQueue.empty()) return nullptr;
    Patron* p = holdQueue.front();
    holdQueue.pop_front();
    return p;
}

bool Item::hasHolds() const { return !holdQueue.empty(); }

std::string Item::display_short_name(const Patron* patron) const{
    std::string availability;
    if (holdQueue.empty()){
        availability = "Available";

    } else if (patron != nullptr && patron->isBorrowed(this)){
            availability = "Borrowed";

    } else if (checkHold(patron)){
            availability = "On Hold";
            
    }else {
        availability = "Has Waitlist"; // add wait time here!
    }
    
    return title.substr(0,15) + " | " + availability;
}

bool Item::isNextHold(Patron* p){
    if(holdQueue.empty()) return false;
    if(p->getEmail() == holdQueue.front()->getEmail()){
        return true;
    }
    return false;
}

bool Item::matchesSearch(std::string term){
    return title.find(term) != std::string::npos;
}

bool Item::checkHold(const Patron* p) const{
    return std::find(holdQueue.begin(), holdQueue.end(), p) != holdQueue.end();
}

void Item::removeHold(Patron* p){
    holdQueue.erase(std::remove(holdQueue.begin(), holdQueue.end(), p), holdQueue.end());
}

std::ostream& operator<<(std::ostream& out, const Item& item){
    out << item.display_short_name();
    return out;
}