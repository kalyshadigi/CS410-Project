#ifndef CATALOG_H
#define CATALOG_H

#include "Item.h"
#include <unordered_map>
#include <vector>
#include <string>

class Catalog {
private:
    std::unordered_map<int, Item*> items;
    int nextIndex = 1;

    /**
     * @returns a list of possible Items that match search term
     *          in the catalog; UP TO 3 RESULTS (for now)
     * @param input search term
     */
    std::vector<Item*> searchForItem(std::string input);


    /**
     * Displays the entire catalog, including IDs and titles
     */
    void displayEverything();

public:
    Catalog() = default;
    bool isValidItemId(int id);
    Item* getItem(int id);

    /**
     * Blocking function, allowing user to search catalog
     */
    void search(const Patron* patron = nullptr);

    /**
     * Blocking function, allowing user to add item to catalog
     */
    void addItem();

    /**
     * Blocking function, allowing user to remove item to catalog
     */
    void removeItem();

    /**
     * Removes item from catalog via id, including removing item from
     * all patrons' list of holds (might need updating w copies)
     * @returns true if successful, else false
     */
    bool removeItem(int id);

    
};

#endif