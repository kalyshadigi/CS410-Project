//Kalyshas  

#include "Clock.h"
#include <iostream>

Clock::Clock(){
    counter = 1;
}

int Clock::getDay(){
    return counter;
}

void Clock::increment(int num){
    counter += num;
}

bool Clock::isDay(int num){
    return counter == num;
}

bool Clock::isPast(int num) const;{
    return counter > num;
}
int Clock::calculateDueDay(int borrowedDays) const {
    return counter + borrowedDays;
}
int Clock::calculateHoldPickupDueDate(int holdWindowDays) const{
    return currentDay + holdWindowDays;
}

int Clock::daysOverdue(int dueDate) const {
    if (!isPast(dueDate)) {
        return 0;
    }
    return counter - dueDate;
}

double Clock::calculateFine(int dueDate, double dailyRate) const {
    return daysOverdue(dueDate) * dailyRate;
}
// void Clock::customerCheckingOut(Patron* currentPatron, Catalog* item){
//     customer = currentPatron;
//     customerItem = item;
//     checkedoutTime = std::chrono::system_clock::now();
// }
//     // these can be changed if they go to fast
// void Clock::clockStatus(){
//         // these get the current time and then give me the current seconds cause a
//         //simulated day will only be 10 seconds this could be adjusted later
//     auto now = std::chrono::system_clock::now();
//     auto elapsedSeconds = std::chrono::duration_cast<std::chrono::seconds>(now - checkedoutTime).count();
//     long days = elapsedSeconds/10;

//     bool overdue = false;
//         //taken out day is just a place holder for now since the catalog area hasnt been 
//         //finished yet
//     if(days > customerItem->takenOutDays){
//         overdue = true;
//     }
//         // think I might a item type and title for those cases of games and other items 
//     std::cout << "\r Customer: " << customer->getUserName() << " " << customer->getId() << std::endl
//               << " Item: " << customerItem->getTitle() << std::endl
//               << " Days Left to Return: " << simulatedDays << std::endl;
// }
