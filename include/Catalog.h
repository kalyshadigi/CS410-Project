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

    /** Text IDs: "10001" (title exists) or "10001-2" (that copy exists) */
    bool isValidItemId(const std::string& id);
    Item* getItem(const std::string& id);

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

    /**
     * For CSV rows; the catalog takes ownership of the pointer.
     *   "10001"   -> title 10001 (created if new), next copy number
     *   "10001-2" -> title 10001 (created if new), copy 2
     * If the title already exists, the passed item is deleted (the row only adds a copy).
     * @returns the copy ID added (e.g. "10001-2"), or "" on failure
     */
    std::string addItemToCatalog(Item* item, const std::string& explicitId);

    /** Loads one CSV; itemType is "books", "audiobooks" or "games" */
    void loadFromCsv(const std::string& filepath, const std::string& itemType);
    void loadAllCatalogCsvs(const std::string& baseDir = "data");

    int addCopy(int id, int today);

    RemoveResult removeCopy(const std::string& copyIdText, int today, bool force = false);

    void checkout(Patron* patron, int id, int today);
    void placeHold(Patron* patron, Item* item, int today);
    bool returnCopy(Patron* patron, const std::string& copyIdText, int today);
    /** Called when the clock moves: drops patrons who missed their pickup */
    void processExpiredHolds(int today);

    
};

#endif