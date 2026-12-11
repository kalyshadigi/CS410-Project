#include "Book.h"
#include <iostream>
#include <string>
#include <limits>

void Book::create_item() {
    std::cout << "Title: ";
    std::getline(std::cin, title);
    std::cout << "Author: ";
    std::getline(std::cin, author);
    std::cout << "Pages: ";

    while (!(std::cin >> pages) || pages <= 0) {
        std::cout << "Invalid input. Please enter a positive integer: ";
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n'); 
    }

    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');

    
}

std::string Book::display_item() const {
    std::string pagesStr = std::to_string(pages);
    return "Book: " + title + " by " + author + "; Total Pages: " + pagesStr; 
}