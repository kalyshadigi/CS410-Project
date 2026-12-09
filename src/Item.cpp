#include "Item.h"
#include "Patron.h"
#include <algorithm>



void Item::addHold(Patron* p, int pickupDueDay) {
    if(p != nullptr){
    holdQueue.push_back(HoldEntry{p, pickupDueDay});
    }
}
void Item::expireHolds(int currentDay) {
    if (currentDay < 0) return;
    while (!holdQueue.empty()) {
        if (holdQueue.front().patron == nullptr ||
            (holdQueue.front().pickupDueDate >= 0 && currentDay > holdQueue.front().pickupDueDate)) {
            holdQueue.pop_front();
        } else {
            break;
        }
    }
}
Patron* Item::nextHold(int currentDay) {
    expireHolds(currentDay);
    if(holdQueue.empty()) return nullptr;
    Patron* p = holdQueue.front().patron;
    holdQueue.pop_front();
    return p;
}

bool Item::hasHolds(int currentDay){
    expireHolds(currentDay); 
    return !holdQueue.empty(); 
}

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

void Item::clearHolds() {     
    holdQueue.clear();
}

bool Item::isNextHold(Patron* p, int currentDay){
    expireHolds(currentDay);
    if(holdQueue.empty()) return false;
    if(p->getEmail() == holdQueue.front().patron->getEmail()){
        return true;
    }
    return false;
}

bool Item::matchesSearch(std::string term){
    return title.find(term) != std::string::npos;
}

bool Item::checkHold(const Patron* p) const{
    return std::any_of(holdQueue.begin(), holdQueue.end(), [p](const HoldEntry& entry) {return entry.patron == p;});
}

void Item::removeHold(Patron* p){
    holdQueue.erase(std::remove_if(holdQueue.begin(), holdQueue.end(), [p](const HoldEntry& entry) { return entry.patron == p;}),
    holdQueue.end());
}

std::ostream& operator<<(std::ostream& out, const Item& item){
    out << item.display_short_name();
    return out;
}