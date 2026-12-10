#ifndef ITEM_H
#define ITEM_H

#include <string>
#include <deque>

class Patron;

class Item {
    friend class Catalog;
protected:
    std::string title, genre;
    struct HoldEntry{
        Patron* patron = nullptr;
        int pickupDueDate = -1;
    };
    std::deque<HoldEntry> holdQueue;
public:
    Item() = default;
    virtual ~Item() = default;
    void addHold(Patron* p, int pickupDueDay = -1);
    void expireHolds(int currentDay);
    void removeHold(Patron* p);
    bool checkHold(const Patron* p) const;
    Patron* nextHold(int currentDay = -1);
    bool hasHolds(int currentDay = -1);
    bool isNextHold(Patron* p, int currentDay = -1);
    void clearHolds();

    virtual void create_item() = 0;
    virtual std::string display_item() const = 0;
    virtual std::string display_short_name(const Patron* patron = nullptr) const;

    /**
     * returns true if this item matches the search input 
     * @param term search word, must be substr of title exactly (for now)
     */
    bool matchesSearch(std::string term);
};

#endif