#include "Library.h"
#include "Person.h"
#include "Patron.h"
#include "Librarian.h"
#include "csv.h"
#include "PasswordUtils.h"

#include <iostream>
#include <stdexcept>
#include <fstream>
#include <sstream>

Library::Library(){
    catalog = new Catalog();
    clock = new Clock();
}

void Library::preloadUsers(const std::string& filename) {
    csv::Rows rows;
    if (!csv::readFile(filename, rows)) {
        std::cout << "Could not open " << filename << std::endl;
        return;
    }

    bool needsResave = false;

    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const size_t line = i + 2;                 // header + 1-based, matches a text editor

        if (row.size() != 4) {
            std::cout << "Skipping malformed row " << line << std::endl;
            continue;
        }

        const std::string& name  = row[0];
        const std::string& email = row[1];
        std::string stored       = row[2];
        const std::string& role  = row[3];

        if (users.count(email)) {
            std::cout << "Skipping duplicate email: " << email << std::endl;
            continue;
        }
        if (stored.empty()) {
            std::cout << "Skipping row " << line << ": empty password" << std::endl;
            continue;
        }

        // Migration: plain-text seed data gets hashed; real Argon2 hashes pass through
        bool migrated = false;
        if (stored.rfind("$argon2", 0) != 0) {
            stored = hashPassword(stored);
            migrated = true;
        }

        try {
            int id = totalUsers + 1;
            if (role == "patron")
                users[email] = new Patron(id, name, email, stored);
            else if (role == "librarian")
                users[email] = new Librarian(id, name, email, stored);
            else {
                std::cout << "Skipping invalid role: " << role << std::endl;
                continue;
            }
            totalUsers = id;
            if (migrated) needsResave = true;
        } catch (const std::invalid_argument& e) {
            std::cout << "Skipping row " << line << ": " << e.what() << std::endl;
        }
    }

    // if (needsResave) saveUsers(filename);
}

Patron* Library::getPatron(const std::string& email) const {
    auto it = users.find(email);
    if (it == users.end()) return nullptr;
    return dynamic_cast<Patron*>(it->second);   // nullptr if it's a Librarian
}

bool Library::patronExists(const std::string& email) const {
    return getPatron(email) != nullptr;
}

void Library::createAccount(bool isLibrarian){
    std::string email;
    std::string name;

    std::cout << "========= CREATE ACCOUNT =========" << std::endl;
    std::cout << "Enter email: ";
    std::getline(std::cin, email);
    std::cout << std::endl;
    if (users.count(email)) {
        std::cout << "This user already exists." << std::endl;
        return;
    }

   std::string password = readPassword("Enter password: ");
    if (password.size() < 8) {
        std::cout << "Password must be at least 8 characters." << std::endl;
        return;
    }
    std::string confirm = readPassword("Confirm password: ");
    if (password != confirm) {
        std::cout << "Passwords do not match." << std::endl;
        return;
    }
    std::cout << std::endl;

    std::cout << "Enter name: ";
    std::getline(std::cin, name);
    std::cout << std::endl;

    std::string hash = hashPassword(password);
    sodium_memzero(&password[0], password.size()); // clears password from memory for security
    sodium_memzero(&confirm[0], confirm.size()); // clears password from memory for security

    totalUsers += 1;
    if (isLibrarian) {
        users[email] = new Librarian(totalUsers, name, email, hash);
    }else {
        users[email] = new Patron(totalUsers, name, email, hash);
    }
    std::cout << "Account Creation Successful!" << std::endl;
    users[email]->displayActions(this); //blocking func
};

void Library::signin(){
    std::string email;

    std::cout << "============ SIGN IN =============" << std::endl;
    std::cout << "Enter email: ";
    std::getline(std::cin, email);
    std::cout << std::endl;
    if (!users.count(email)) {
        std::cout << "This email is not associated with an account." << std::endl;
        return;
    }

    std::string password = readPassword("Enter password: ");
    
    auto it = users.find(email);
    bool ok = (it != users.end()) && it->second->signIn(email, password);
    sodium_memzero(&password[0], password.size());

    if (!ok) {
        std::cout << "Incorrect email or password." << std::endl;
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