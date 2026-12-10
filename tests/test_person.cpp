#include "Person.h"

#include <string>
#include <stdexcept>
#include <gtest/gtest.h>

// Non-virtual subclass of Person for testing.
class TestPerson : public Person {
public:
    TestPerson(int id, std::string name,
               std::string email, std::string password)
        : Person(id, std::move(name),
                 std::move(email), std::move(password)) {}

    // Empty implementation because these tests don't need a menu.
    void displayActions(Library* lib) override {}
};

// Business Rules
TEST(PersonTest, NegativeID) {
    EXPECT_THROW(TestPerson(-1, "Name", "Email", "Password"), std::invalid_argument);
}

TEST(PersonTest, EmptyName) {
    EXPECT_THROW(TestPerson(1, "", "Email", "Password"), std::invalid_argument);
}

TEST(PersonTest, EmptyEmail) {
    EXPECT_THROW(TestPerson(1, "Name", "", "Password"), std::invalid_argument);
}

TEST(PersonTest, EmptyPassword) {
    EXPECT_THROW(TestPerson(1, "Name", "Email", ""), std::invalid_argument);
}

// Valid Construction Test

TEST(PersonTest, ValidPersonConstruction) {
    TestPerson person(
        1, "Bob", "fake@example.com", "Password"
    );

    EXPECT_EQ(person.getId(), 1);
    EXPECT_EQ(person.getUserName(), "Bob");
    EXPECT_EQ(person.getEmail(), "fake@example.com");
}