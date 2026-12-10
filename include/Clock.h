//Kalysha


#ifndef CLOCK_H
#define CLOCK_H

#include <iostream>
#include <chrono>

#include "Patron.h"
#include "Catalog.h"

class Clock {
private:
    int counter;
    Patron* customer;
    Catalog* customerItem;
    std::chrono::system_clock::time_point checkedoutTime;
    int currentDay;

public:
    Clock();
    
    int getDay() const;
    void increment(int num);
    bool isDay(int num) const;
    bool isPast(int num) const;

    //fines and due dates
    int calculateDueDay(int borrowedDays) const;
    int calculateHoldPickupDueDate(int holdWindowDays) const;
    int daysOverdue(int dueDate) const;
    double calculateFine(int dueDate, double dailyRate) const;

    // Member functions
    void customerCheckingOut(Patron* currentPatron, Catalog* item);
    void clockStatus();
};

#endif