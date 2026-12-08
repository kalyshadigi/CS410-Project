#ifndef CATALOG_H
#define CATALOG_H

#include "Item.h"
#include <unordered_map>
#include <vector>
#include <string>

class Catalog {
private:
    std::unordered_map<int, Item*> items;
    int nextIdFor(int prefix) const;

    /**
     * @returns a list of possible Items that match search term
     *          in the catalog; UP TO 3 RESULTS (for now)
     * @param input search term
     */
    std::vector<Item*> searchForItem(std::string input);


    /**
     * Displays the entire catalog, including IDs and titles
     */
    void displayEverything(int today = 0);

public:
    enum class RemoveResult { Removed, TitleRemoved, InvalidId, NoSuchCopy, CheckedOut, NeedsConfirm};

    Catalog() = default;
    bool isValidItemId(int id);
    Item* getItem(int id);

    /**
     * Blocking function, allowing user to search catalog
     */
    void search(const Patron* patron = nullptr, int today = 0);

    /**
     * Blocking function, allowing user to add item to catalog
     */
    void addItem(int today = 0);

    /**
     * Blocking function, allowing user to remove item to catalog
     */
    void removeItem(int today = 0);

    /**
     * Removes item from catalog via id, including removing item from
     * all patrons' list of holds (might need updating w copies)
     * @returns true if successful, else false
     */
    bool removeTitle(int id);

    int addItemToCatalog(Item* item);

    int addCopy(int id, int today);

    RemoveResult removeCopy(const std::string& copyIdText, int today, bool force = false);

    void checkout(Patron* patron, int id, int today);
    void placeHold(Patron* patron, Item* item, int today);
    bool returnCopy(Patron* patron, const std::string& copyIdText, int today);

    
};

#endif