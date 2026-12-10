#include "Library.h"
#include "Person.h"
#include "Patron.h"
#include "Librarian.h"

#include <fstream>
#include <sstream>

Library::Library(){
    catalog = new Catalog();
    clock = new Clock();
    catalog->loadAllCatalogCsvs("data");
}

/**
 * CSV parser adapted from:
 * https://mojoauth.com/dev-guides/serialize-and-deserialize-csv-with-cpp
 *
 * Original source accessed December 2026.
 * May be modified for use in the CS410 Library project.
 */
std::vector<std::vector<std::string>> parse(const std::string& in) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool inq = false;
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (inq) {
            if (c == '"' && i + 1 < in.size() && in[i + 1] == '"') { field += '"'; ++i; }
            else if (c == '"') inq = false;
            else field += c;
        } else if (c == '"') inq = true;
        else if (c == ',') { row.push_back(field); field.clear(); }
        else if (c == '\n') { row.push_back(field); field.clear(); rows.push_back(row); row.clear(); }
        else if (c != '\r') field += c;
    }
    if (!field.empty() || !row.empty()) { row.push_back(field); rows.push_back(row); }
    return rows;
}

void Library::preloadUsers(const std::string& filename){
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cout << "Could not open " << filename << std::endl;
        return;
    }

    // grabs entire file to load into parse()
    std::stringstream buffer;
    buffer << file.rdbuf();

    auto rows = parse(buffer.str());

    // Skip header
    for (size_t i = 1; i < rows.size(); ++i) {
        const auto& row = rows[i];

        if (row.size() != 4) {
            std::cout << "Skipping malformed row " << i+1 << std::endl;
            continue;
        }

        const std::string& name = row[0];
        const std::string& email = row[1];
        const std::string& password = row[2];
        const std::string& role = row[3];

        if (role == "patron") {
            users[email] = new Patron(++totalUsers, name, email, password);
        
        } else if (role == "librarian") {
            users[email] = new Librarian(++totalUsers, name, email, password);
        
        } else {
            std::cout << "Skipping invalid role: " << role << std::endl;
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
    return nullptr;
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
    catalog->processExpiredHolds(clock->getDay()); //missed pickups pass to the next in line
};