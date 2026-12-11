#ifndef LIBRARIAN_H
#define LIBRARIAN_H

#include "Person.h"

class Librarian : public Person {
public:
    Librarian(int personId, std::string personName, std::string personEmail, std::string personPassword);
    static const int FINE_THRESHOLD = 100; // patron with fines at this int and higher can't checkout
    
    /**
     * Blocking function that displays UI and implements logic
     * for librarian to check out book for patron
     * @param lib the library object associated with this librarian
     */
    void checkoutBook(Library* lib);
    

    /**
     * Blocking function that displays the user options
     * for a librarian
     */
    void displayActions(Library* lib) override;
};

#endif