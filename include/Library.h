#ifndef LIBRARY_H
#define LIBRARY_H
#include <iostream>
#include <unordered_map>
#include <string>
#include <vector>

#include <Person.h>
#include <Catalog.h>
#include <Clock.h>

class Library {
private:
    /**
     * Initializes with one default account:
     * Librarian w credentials ("admin", "password")
     */
    std::unordered_map<std::string, Person*> users;
    int totalUsers = 0;
public:
    Catalog* catalog;
    Clock* clock;
    
    Library();

    /**
     * @param csv file to load user data
     * format: id,name,email,password,role
     * (currently not accepting commas in any field)
     */
    bool preloadUsers(const std::string& filename);
    bool preloadUsers(const std::string& filename);   // now returns true if any password was migrated
    void saveUsers(const std::string& filename) const;
    void loadAccounts(const std::string& accountsFile = "data/Accounts.csv",
        const std::string& seedFile     = "data/users_demo.csv");
    std::string accountsPath = "data/Accounts.csv";

    Patron* getPatron(const std::string& email) const;
    bool patronExists(const std::string& email) const;

    /**
     * Blocking function that allows user to create and
     * sign in to a new account
     */
    void createAccount(bool isLibrarian);

    /**
    * Blocking function that allows user to sign into
    * their account
    */
    void signin();

    /**
    * Blocking function that allows user to insert
    * however many days they want to increment the 
    * clock by
    */
    void incrementClock();
};

#endif