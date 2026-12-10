//Kalyshas  

#include "Clock.h"
#include <iostream>

Clock::Clock() {
    counter = 1;
}

int Clock::getDay() const {
    return counter;
}

void Clock::increment(int num) {
    counter += num;
}

bool Clock::isDay(int num) const {
    return counter == num;
}

bool Clock::isPast(int num) const {
    return counter > num;
}

int Clock::calculateDueDay(int borrowedDays) const {
    return counter + borrowedDays;
}

int Clock::calculateHoldPickupDueDate(int holdWindowDays) const {
    return counter + holdWindowDays;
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
