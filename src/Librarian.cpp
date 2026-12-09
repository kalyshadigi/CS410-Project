#include "Librarian.h"
#include "Library.h"

Librarian::Librarian(int personId, std::string personName, std::string personEmail, std::string personPassword)
    : Person(personId, personName, personEmail, personPassword) {}

void Librarian::checkoutBook(Library* lib) {
    std::string response;
    
    std::cout << "Enter Patron Email: ";
    getline(std::cin >> std::ws, response);
    std::cout << std::endl;

    if(!lib->patronExists(response)){
        std::cout << "Patron Email not in system." << std::endl;
        return;
    }
    Patron* pat = lib->getPatron(response);

    std::cout << "Enter Item ID: ";
    getline(std::cin >> std::ws, response);
    std::cout << std::endl;

    int id;
    try {
        id = stoi(response);
    }
    catch (const std::logic_error& e){
        std::cout << "Invalid Item ID" << std::endl;
        return;
    }
    

    if (!lib->catalog->isValidItemId(std::to_string(id))) {
        std::cout << "Item ID not found." << std::endl;
        return;
    }

    Item* item = lib->catalog->getItem(std::to_string(id));
    
    if (!item->hasHolds() || item->isNextHold(pat)) {
        pat->borrowBook(id, item);
        item->addHold(pat);
        std::cout << "Success! This item has been checked out." << std::endl;
    } else if (item->checkHold(pat)){
        std::cout << "This item is already on hold for patron." << std::endl;
    } else {
        std::cout << "This item is currently unavailable to check out." << std::endl;
        item->addHold(pat);
        pat->addHold(id, item);
        std::cout << "You have been added to the end of the hold queue." << std::endl;
    }
}


void Librarian::displayActions(Library* lib) {
    bool inLoop = true;
    std::string response;
    while (inLoop) {
        std::cout << std::endl << getUserName() << "'s Dashboard" << std::endl;
        std::cout << "==================================" << std::endl;
        std::cout << "Email: " << getEmail() << std::endl;
        std::cout << "============== MENU ==============" << std::endl;
        std::cout << "1) Search Catalog" << std::endl;
        std::cout << "2) Checkout Item for Patron" << std::endl;
        std::cout << "3) Add to Catalog" << std::endl;
        std::cout << "4) Remove from Catalog" << std::endl;
        std::cout << "5) SIGN OUT" << std::endl;
        std::cout << "==================================" << std::endl;
        std::cout << "Enter an integer: ";
        getline(std::cin >> std::ws, response);
        std::cout << std::endl;

        if (response == "1"){ //search catalog
            lib->catalog->search();

        } else if (response == "2"){ //checkout item
            checkoutBook(lib);
            
        } else if (response == "3"){ //add to catalog
            lib->catalog->addItem();
        
        } else if (response == "4") { // remove from catalog
            int removeId = 0;
            std::cout << "Enter item ID to remove: ";
            std::cin >> removeId;
            std::cin.ignore();
            lib->catalog->removeItem(removeId);
        }else if (response == "5"){ //sign out
            inLoop = false;
        }
    }
}