#include "Person.h"
#include "PasswordUtils.h"
#include <string>
#include <stdexcept>

Person::Person(int personId, std::string personName, std::string personEmail, std::string personPassword) {
        if (personId <= 0) {
            throw std::invalid_argument("Person ID must be positive");
        }
        if (personName.empty() || personEmail.empty() || personPassword.empty()) {
            throw std::invalid_argument("Empty person name, email, or password");
        }
    id = personId;
    userName = std::move(personName);
    email = std::move(personEmail);
    passwordHash = std::move(personPassword);
    isSignedIn = false;
}

int Person::getId() const {
    return id;
}

std::string Person::getUserName() const {
    return userName;
}

std::string Person::getEmail() const {
    return email;
}

bool Person::verifyPassword(const std::string& plain) const {
    return ::verifyPassword(passwordHash, plain);
}

const std::string& Person::getPasswordHash() const {
    return passwordHash;
}

bool Person::signIn(std::string email, std::string password){
    if (this->email == email && verifyPassword(password) == true) {
        isSignedIn = true;
        return true;
    }
    return false;
}
        
void Person::signOut() {
    isSignedIn = false;
}
