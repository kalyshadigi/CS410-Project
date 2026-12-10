#ifndef PATRON_H
#define PATRON_H
#include <vector>
#include <string>
#include <unordered_map>

#include "Person.h"

class Patron : public Person {
private:
    double accountDebt;
    std::unordered_map<std::string, Item*> borrowedBooks; // Id, Title
    std::unordered_map<int, Item*> itemsOnHold; // Id, Item
    static const int LOST_ITEM_FINE = 75;

public:
    static constexpr double LATE_FEE_PER_DAY = 1.00;   // flat fee per day late

    Patron(int personId, std::string personName, std::string personEmail, std::string personPassword);
    double getAccountDebt();
    double payAccountDebt(double amount);
    void addLateFee(int daysLate);   // adds daysLate * LATE_FEE_PER_DAY to the balance
    std::vector<std::string> getBorrowedBooks() const;
    void borrowBook(const std::string& copyId, Item* book);
    void removeBorrowedItem(const std::string& copyId);
    bool hasBorrowed(const std::string& copyId) const;

    /**
     * @returns true if item is borrowed by patron
     */
    bool isBorrowed(const Item* item) const;

    /**
     * @returns true if item is on hold by patron
     */
    bool isOnHold(const Item* item) const;

    /**
     * Removes item from list of holds
     * @returns false if item not found
     */
    bool removeHold(int id);

    /**
     * Adds an item to patrons holds
     * Similarly, patron *must* be added to an item's hold queue too
     * @param id of item
     * @param item to add to the patron's list
     */
    void addHold(int id, Item* item);

    /**
     * Blocking function w UI to remove hold for patron
     */
    void removeHold(Library* lib);

    /**
     * Blocking function that displays the user options
     * for a patron
     */
    void displayActions(Library* lib) override;
};

#endif