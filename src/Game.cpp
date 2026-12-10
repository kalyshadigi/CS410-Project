#include "Game.h"
#include <iostream>

void Game::create_item() {
    std::cout << "Title: ";
    std::getline(std::cin, title);
    std::cout << "Maturity Rating: ";
    std::getline(std::cin, rating);
    std::cout << "Platform (PC, PS4, PS5, Xbox One, Xbox Series, Switch, Switch 2): ";
    std::getline(std::cin, platform);
    //std::cin.ignore();
}

std::string Game::display_item() const {
    return "Game Title: " + title + " Rated:  " + rating + " by the ESRB"; 
}