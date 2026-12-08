#include "Patron.h"
#include "Clock.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <stdexcept>
#include "Library.h"


Patron::Patron(int personId, std::string personName, std::string personEmail, std::string personPassword)
    : Person(personId, personName, personEmail, personPassword), accountDebt(0.0) {}

double Patron::getAccountDebt() {
    // Enter logic for calculating account debt, based off clock and borrowed books.
    return accountDebt;
}
double Patron::payAccountDebt(double amount) {
    if (amount > accountDebt) {
        amount = accountDebt;
    }
    accountDebt -= amount;
    return amount;
}

std::vector<std::string> Patron::getBorrowedBooks() const {
    std::vector<std::string> books;
    for (const auto& pair : borrowedBooks) {
        books.push_back(std::to_string(pair.first) + ". " + pair.second->display_short_name(this));
    }
    return books;
}

void Patron::removeBorrowedItem(int id) {
    borrowedBooks.erase(id);
}

void Patron::borrowBook(int id, Item* book) {
    borrowedBooks[id] = book;
    itemsOnHold.erase(id);
}

void Patron::returnBook(int id, Item* book) {
    // if (getAccountDebt() > 0) {
    //     throw std::runtime_error("Please pay your account debt before returning books.");
    // }
    borrowedBooks.erase(id);
    if(book->isNextHold(this)){
        book->nextHold();
    }
}

void Patron::addHold(int id, Item* item){
    itemsOnHold[id] = item;
}

bool Patron::removeHold(int id){
    return itemsOnHold.erase(id);
}

bool Patron::isBorrowed(const Item* item) const{
    for (const auto& pair : borrowedBooks){
        if (pair.second == item){
            return true;
        }
    }
    return false;
}

void Patron::removeHold(){
    std::string response;
    std::cout << "Enter an integer: ";
    getline(std::cin >> std::ws, response);
    std::cout << std::endl;
    try {
        int id = stoi(response);
        if(!itemsOnHold.count(id)){
            std::cout << "Error: Item ID not found." << std::endl;
            return;
        }
        itemsOnHold[id]->removeHold(this);
        itemsOnHold.erase(id);
        std::cout << "Success! Hold removed." << std::endl;
    }
    catch (const std::logic_error& e){
        std::cout << "Error: Invalid Item ID." << std::endl;
    }
    
}

void Patron::displayActions(Library* lib) {
    bool inLoop = true;
    std::string response;
    while (inLoop) {
        std::cout << std::endl << getUserName() << "'s Dashboard" << std::endl;
        std::cout << "==================================" << std::endl;
        std::cout << "Email: " << getEmail() << std::endl;
        std::cout << "Fees: " << getAccountDebt() << std::endl;
        std::cout << "============== MENU ==============" << std::endl;
        std::cout << "1) Pay Fees" << std::endl;
        std::cout << "2) View Borrowed Items" << std::endl;
        std::cout << "3) View Items on Hold" << std::endl;
        std::cout << "4) Return Item" << std::endl;
        std::cout << "5) Report Lost Item" << std::endl;
        std::cout << "6) Search Catalog" << std::endl;
        std::cout << "7) SIGN OUT" << std::endl;
        std::cout << "==================================" << std::endl;
        std::cout << "Enter an integer: ";
        getline(std::cin >> std::ws, response);
        std::cout << std::endl;

        if (response == "1"){ //pay fees
            std::cout << "============ PAY FEES ============" << std::endl;
            if (!accountDebt) {
                std::cout << "This account does not have any fees." << std::endl;
                continue;
            } 
            double amount;
            std::cout << "Enter amount to pay: $";
            std::cin >> amount;
            payAccountDebt(amount);
            amount = (accountDebt-amount > 0 ? 0 : amount-accountDebt);
            std::cout << "Transaction Complete! Amount returned: $" << amount << std::endl;

        } else if (response == "2"){ //view borrowed items
            std::cout << "======== BORRORWED ITEMS =========" << std::endl;
            for (auto& book : getBorrowedBooks()){
                std::cout << book << std::endl;
            }
            
        } else if (response == "3"){ //view items on hold
            std::cout << "========= ITEMS ON HOLD ==========" << std::endl;
            std::cout << "Availability | ID | Title" << std::endl;
            for (const auto& [id, item] : itemsOnHold){
                if (item->isNextHold(this)){
                    std::cout << "Available    |  "; //add pickup deadline
                } else {
                    std::cout << "Unavailable  |  "; // add wait times
                }

                std::cout << id << " | " << item->display_short_name(this) << std::endl;
            }
            std::cout << "Would you like to remove a hold? (Y/N): ";
            getline(std::cin >> std::ws, response);
            std::cout << std::endl;

            if(response == "Y" || response == "y" || response == "yes" || response == "YES"){
                removeHold();
            }
            
        }else if (response == "4"){ //return an item
            std::cout << "=========== ITEM RETURN ==========" << std::endl;
            std::cout << "Enter Item ID to return: ";
            getline(std::cin, response);
            std::cout << std::endl;

            if (!lib->catalog->isValidItemId(stoi(response))){
                std::cout << "Invalid Item ID" << std::endl;
                continue;
            }
            returnBook(stoi(response), lib->catalog->getItem(stoi(response)));
        
        }else if (response == "5"){ //report item as lost
            std::cout << "======== REPORT LOST ITEM ========" << std::endl;
            std::cout << "Enter Item ID of lost item: ";
            getline(std::cin, response);
            std::cout << std::endl;

            try {
                int id = stoi(response);
                if (!borrowedBooks.count(id)){
                    std::cout << "Error: Item ID not found." << std::endl;
                    continue;;
                }
                borrowedBooks.erase(id);
                lib->catalog->removeItem(id);
                accountDebt += LOST_ITEM_FINE;

                std::cout << "Success! Item reported as lost." << std::endl;
                std::cout << "A fine has been posted to your account." << std::endl;
            }
            catch (const std::logic_error& e){
                std::cout << "Error: Invalid Item ID." << std::endl;
            }
        
        }else if (response == "6"){ //search items
            lib->catalog->search(this);

        }else if (response == "7"){ //sign out
            inLoop = false;
        }
    }
}
