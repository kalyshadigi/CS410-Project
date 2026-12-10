#ifndef ITEM_H
#define ITEM_H

#include <string>
#include <deque>
#include <vector>
#include <unordered_map>

class Patron;

enum class CopyStatus{
    AVAILABLE,
    CHECKED_OUT
};

struct Copy{
    int copyNum = 0;
    CopyStatus status = CopyStatus::AVAILABLE;
    Patron* borrower = nullptr;
    int dueDay = 0;
};

class Item {
protected:
    int id = 0;
    std::string title;
    std::deque<Patron*> holdQueue;
    std::vector<Copy> copies;
    int nextCopyNum = 1;
    std::unordered_map<const Patron*, int> pickupDeadlines;

public:
    Item() = default;
    /** For CSV rows: idText may be "10001" or "10001-2" (only the base ID is kept) */
    Item(const std::string& idText, std::string itemTitle);
    virtual ~Item() = default;

    int getId() const {return id;}
    void setId(int newId) {id = newId;}
    const std::string& getTitle() const {return title;}

    //id prefixes
    virtual int idPrefix() const = 0;

    //** Add next copy number; @returns that number */
    int addCopy();
    /** Adds a copy with a specific number (CSV rows); false if it already exists */
    bool addCopyWithNumber(int copyNum);
    bool eraseCopy(int copyNum);
    Copy* findCopy(int copyNum);
    Copy* findAvailableCopy();
    int countAvailable() const;
    int copyCount() const {return static_cast<int>(copies.size());}
    const std::vector<Copy>& getCopies() const {return copies;}
    bool patronHasCopy(const Patron* p) const;

    //handle queue when multiple copies
    int queuePosition(const Patron* p) const;
    bool isEligible(const Patron* p) const;
    int pickupDeadlineFor(const Patron* p) const;
    void refreshEligibility(int today);
    /** Drops eligible patrons who missed their pickup; @returns who was dropped */
    std::vector<Patron*> expireHolds(int today);

    //copy circulation
    int checkoutCopy(Patron* p, int today);
    bool returnCopy(int copyNum, int today);

    //waittime splits for multiple copies
    int estimateWait(int position, int today) const;
    std::string availabilityText(int today) const;

    void addHold(Patron* p);
    void removeHold(Patron* p);
    bool checkHold(const Patron* p) const;
    Patron* nextHold();
    bool hasHolds() const;
    void clearHolds();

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