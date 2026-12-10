#include "Item.h"
#include "Patron.h"
#include "IdUtils.h"
#include <algorithm>
#include <iostream>

void Item::addHold(Patron* p) {holdQueue.push_back(p); }

Patron* Item::nextHold() {
    if(holdQueue.empty()) return nullptr;
    Patron* p = holdQueue.front();
    holdQueue.pop_front();
    pickupDeadlines.erase(p);
    return p;
}

bool Item::hasHolds() const { return !holdQueue.empty(); }

std::string Item::display_short_name(const Patron* patron) const{
    std::string availability;
    if (copies.empty() || countAvailable() > static_cast<int>(holdQueue.size())){
        availability = "Available";

    } else if (patron != nullptr && patron->isBorrowed(this)){
            availability = "Borrowed";

    } else if (checkHold(patron)){
            availability = "On Hold";
    }else if(holdQueue.empty()){
        availability = "Checked Out";
    }else {
        availability = "Has Waitlist"; // add wait time here!
    }
    
    std::string shortTitle = title.size() > 15 ? title.substr(0,15) + "..." : title;
    return shortTitle + " | " + availability;
}

bool Item::isNextHold(Patron* p){
    if(holdQueue.empty()) return false;
    if(p->getEmail() == holdQueue.front()->getEmail()){
        return true;
    }
    return false;
}

bool Item::matchesSearch(std::string term){
    // case-insensitive: compare lowercase copies of both
    std::string lowerTitle = title;
    for (char& c : lowerTitle) c = ids::toLowerChar(c);
    for (char& c : term) c = ids::toLowerChar(c);
    return lowerTitle.find(term) != std::string::npos;
}

bool Item::checkHold(const Patron* p) const{
    return std::find(holdQueue.begin(), holdQueue.end(), p) != holdQueue.end();
}

Item::Item(const std::string& idText, std::string itemTitle) : title(std::move(itemTitle)) {
    auto parsed = ids::parseAnyId(idText);
    id = parsed ? parsed->base : 0;
}

bool Item::addCopyWithNumber(int copyNum) {
    if (copyNum < 1 || findCopy(copyNum) != nullptr) return false;
    Copy c;
    c.copyNum = copyNum;
    copies.push_back(c);
    if (copyNum >= nextCopyNum) nextCopyNum = copyNum + 1;
    return true;
}

void Item::clearHolds() {
    holdQueue.clear();
    pickupDeadlines.clear();
}

std::vector<Patron*> Item::expireHolds(int today) {
    std::vector<Patron*> missed;
    for (Patron* p : holdQueue) {
        int deadline = pickupDeadlineFor(p);
        if (deadline != 0 && today > deadline) missed.push_back(p);
    }
    for (Patron* p : missed) removeHold(p);
    refreshEligibility(today);                   // the next people in line move up
    return missed;
}

void Item::removeHold(Patron* p){
    holdQueue.erase(std::remove(holdQueue.begin(), holdQueue.end(), p), holdQueue.end());
    pickupDeadlines.erase(p);
}

int Item::addCopy(){
    Copy c;
    c.copyNum = nextCopyNum++;
    copies.push_back(c);
    return c.copyNum;
}

bool Item::eraseCopy(int copyNum){
    for(auto it = copies.begin(); it != copies.end(); ++it){
        if(it->copyNum == copyNum){
            copies.erase(it);
            return true;
        }
    }
    return false;
}

Copy* Item::findCopy(int copyNum){
    for(auto& c : copies){
        if(c.copyNum == copyNum) return &c;
    }
    return nullptr;
}

Copy* Item::findAvailableCopy(){
    for(auto& c : copies){
        if(c.status == CopyStatus::AVAILABLE) return &c;
    }
    return nullptr;
}

int Item::countAvailable() const{
    int n = 0;
    for(const auto& c : copies){
        if(c.status == CopyStatus::AVAILABLE) n++;
    }
    return n;
}

bool Item::patronHasCopy(const Patron* p) const{
    for(const auto& c : copies){
        if(c.status == CopyStatus::CHECKED_OUT && c.borrower == p) return true;
    }
    return false;
}

int Item::queuePosition(const Patron* p) const{
    for(size_t i = 0; i < holdQueue.size(); i++){
        if(holdQueue[i] == p) return static_cast<int>(i);
    }
    return -1;
}

bool Item::isEligible(const Patron* p) const{
    int avail = countAvailable();
    int pos = queuePosition(p);
    if(pos >= 0) return pos < avail;
    return avail > static_cast<int>(holdQueue.size());
}

int Item::pickupDeadlineFor(const Patron* p) const{
    auto it = pickupDeadlines.find(p);
    return it == pickupDeadlines.end() ? 0 : it->second;
}

void Item::refreshEligibility(int today){
    int avail = countAvailable();
    for(size_t i = 0; i < holdQueue.size(); i++){
        Patron* p = holdQueue[i];
        if(static_cast<int>(i) < avail){
            if(pickupDeadlines.count(p) == 0){
                pickupDeadlines[p] = today + ids::HOLD_PICKUP_DAYS;
                std::cout << "[Notice] " << p->getUserName() << ": "<< title
                            <<" is ready, pick up by day " << pickupDeadlines[p] << std::endl;
            }
        }else{
            pickupDeadlines.erase(p);
            }
    }
}

int Item::checkoutCopy(Patron* p, int today){
    Copy* copy = findAvailableCopy();
    if(copy == nullptr) return 0;
    copy->status = CopyStatus::CHECKED_OUT;
    copy->borrower = p;
    copy->dueDay = today + ids::LOAN_DAYS;
    int copyNum = copy->copyNum;
    removeHold(p);
    refreshEligibility(today);
    return copyNum;
}

bool Item::returnCopy(int copyNum, int today){
    Copy* copy = findCopy(copyNum);
    if(copy == nullptr || copy->status != CopyStatus::CHECKED_OUT) return false;
    copy->status = CopyStatus::AVAILABLE;
    copy->borrower = nullptr;
    copy->dueDay = 0;
    refreshEligibility(today);
    return true;
}

int Item::estimateWait(int position, int today) const{
    if(copies.empty()) return -1;
    int avail = countAvailable();
    if(position < avail) return 0;

    std::vector<int> dues;
    for(const auto& c : copies){
        if(c.status == CopyStatus::CHECKED_OUT) dues.push_back(c.dueDay);
    }
    if(dues.empty()) return -1;
    std::sort(dues.begin(),dues.end());

    int k = position - avail;
    int m = static_cast<int>(dues.size());
    int round = k/m;
    int which = k%m;
    return (std::max)(0,dues[which] - today) + round * ids::LOAN_DAYS;
}

std::string Item::availabilityText(int today) const{
    int avail = countAvailable();
    std::string text = std::to_string(avail) + " of " + std::to_string(copies.size()) + " available";
    if(!holdQueue.empty()){
        text += ", " + std::to_string(holdQueue.size()) + " waiting";
    }
    if(avail == 0){
        int wait = estimateWait(static_cast<int>(holdQueue.size()), today);
        if(wait >= 0){
            text += ", next copy in ~" + std::to_string(wait) + " days";
        }
    }
    return text;
}

std::ostream& operator<<(std::ostream& out, const Item& item){
    out << item.display_short_name();
    return out;
}