#include "Library.h"
#include "Person.h"
#include "Patron.h"
#include "Librarian.h"

#include <fstream>
#include <sstream>

Library::Library(){
    catalog = new Catalog();
    clock = new Clock();
}

void Library::preloadUsers(const std::string& filename){
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cout << "Could not open " << filename << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line); // skip header

    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }

        std::stringstream ss(line);
        std::string name, email, password, role;

        std::getline(ss, name, ',');
        std::getline(ss, email, ',');
        std::getline(ss, password, ',');
        std::getline(ss, role, ',');

        totalUsers++;
        if (role == "patron") {
            users[email] = new Patron(totalUsers, name, email, password);
        }
        else if (role == "librarian") {
            users[email] = new Librarian(totalUsers, name, email, password);
        }
        else {
            totalUsers--; //hmm ig just skip this line in the csv if patron/librarian don't match
        }
    }
}

bool Library::patronExists(std::string email){
    for (auto& pair : users){
        if (pair.first == email){
            if (Patron* p = dynamic_cast<Patron*>(pair.second)){
                return true;
            } else {false;}
        }
    }
    return false;
};

Patron* Library::getPatron(std::string email){
    for (auto& pair : users){
        if (pair.first == email){
            if (Patron* p = dynamic_cast<Patron*>(pair.second)){
                return p;
            } else {false;}
        }
    }
}

void Library::createAccount(bool isLibrarian){
    std::string email;
    std::string password;
    std::string name;

    std::cout << "========= CREATE ACCOUNT =========" << std::endl;
    std::cout << "Enter email: ";
    std::getline(std::cin, email);
    std::cout << std::endl;
    if (users.count(email)) {
        std::cout << "This user already exists." << std::endl;
        return;
    }
    std::cout << "Enter password: ";
    std::getline(std::cin, password);
    std::cout << std::endl;
    std::cout << "Enter name: ";
    std::getline(std::cin, name);
    std::cout << std::endl;

    totalUsers += 1;
    if (isLibrarian) {
        users[email] = new Librarian(totalUsers, name, email, password);
    }else {
        users[email] = new Patron(totalUsers, name, email, password);
    }
    std::cout << "Account Creatation Successful!" << std::endl;
    users[email]->displayActions(this); //blocking func
};

void Library::signin(){
    std::string email;
    std::string password;

    std::cout << "============ SIGN IN =============" << std::endl;
    std::cout << "Enter email: ";
    std::getline(std::cin, email);
    std::cout << std::endl;
    if (!users.count(email)) {
        std::cout << "This email is not associated with an account." << std::endl;
        return;
    }

    std::cout << "Enter password: ";
    std::getline(std::cin, password);
    std::cout << std::endl;
    if (!users[email]->signIn(email, password)){
        std::cout << "Incorrect password." << std::endl;
        return;
    }

    users[email]->displayActions(this); //blocking func
};

// will be revised once the Clock class docs are in
void Library::incrementClock(){
    int daysToAdd;
    
    std::cout << "======== INCREMENT CLOCK =========" << std::endl;
    std::cout << "It is currently Day " << clock->getDay() << std::endl;
    std::cout << "Enter number of days to add: ";
    std::cin >> daysToAdd;
    clock->increment(daysToAdd);
    std::cout << "\n Success! It is now Day " << clock->getDay() << std::endl;
};