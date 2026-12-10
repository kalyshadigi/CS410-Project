#ifndef CATALOG_H
#define CATALOG_H

#include "Item.h"
#include <unordered_map>
#include <vector>
#include <string>

class Patron;

class Catalog {
private:
    std::unordered_map<std::string, Item*> items;
    std::vector<Patron*> patrons;
    int nextIndex = 1;
    std::string dataDir = "data/Items";
    bool catalogLoaded = false; // Flag to indicate if the catalog has been loaded from CSV files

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

    void setPatrons(const std::vector<Patron*>& patronList);
    void addPatron(Patron* patron);


    bool isValidItemId(const std::string& id);
    Item* getItem(const std::string& id);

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
    void removeItem(int id);

    void addItemToCatalog(Item* item, const std::string& explicitId = "");
    void displayEverything() const;

    void loadFromCsv(const std::string& filepath, const std::string& itemType);
    void loadAllCatalogCsvs(const std::string& dataDir);
    bool saveAllCatalogCsvs(const std::string& dataDir) const;

};

#endif