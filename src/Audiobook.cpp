#include "Audiobook.h"
#include <iostream>
#include <limits>

void Audiobook::create_item() {
    std::cout << "Title: ";
    std::getline(std::cin, title);
    std::cout << "Author: ";
    std::getline(std::cin, author);
    std::cout << "Narrator: ";
    std::getline(std::cin, narrator);
    std::cout << "Total Minutes: ";
    
    while (!(std::cin >> duration) || duration <= 0) {
        std::cout << "Invalid input. Please enter a positive integer: ";
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n'); 
    }

    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
}

std::string Audiobook::display_item() const {
    std::string durationStr = std::to_string(duration);
    return "Title: " + title + " by " + author + "; Narrated by: " + narrator + "\nTotal Duration: " + durationStr + "(mins)";
}