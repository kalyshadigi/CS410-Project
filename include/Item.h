#ifndef ITEM_H
#define ITEM_H

#include <string>
#include <deque>

class Patron;

class Item {
protected:
    std::string title;
    std::deque<Patron*> holdQueue;

public:
    Item() = default;
    virtual ~Item() = default;

    void addHold(Patron* p);
    void removeHold(Patron* p);
    bool checkHold(const Patron* p) const;
    Patron* nextHold();
    bool hasHolds() const;

    virtual void create_item() = 0;
    virtual std::string display_item() const = 0;
    virtual std::string display_short_name(const Patron* patron = nullptr) const;

    /**
     * returns true if patron is next in queue for hold
     */
    bool isNextHold(Patron *p);

    /**
     * returns true if this item matches the search input 
     * @param term search word, must be substr of title exactly (for now)
     */
    bool matchesSearch(std::string term);
};

#endif