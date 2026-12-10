//tests/test_copies.cpp
//Item IDs, multiple copies, top-N hold eligibility, wait time
//split between copies, and removing one copy at a time.
#include <gtest/gtest.h>

#include <iostream>
#include <sstream>
#include <string>

#include "Audiobook.h"
#include "Book.h"
#include "Catalog.h"
#include "Game.h"
#include "IdUtils.h"
#include "Patron.h"

namespace {

// Keeps menu and [Notice] output out of the test log
class QuietOutput {
    std::ostringstream sink;
    std::streambuf* original;
public:
    QuietOutput() { original = std::cout.rdbuf(sink.rdbuf()); }
    ~QuietOutput() { std::cout.rdbuf(original); }
};

// Feeds text to std::cin for the create_item() prompts
template <typename T>
T* makeItem(const std::string& input) {
    QuietOutput quiet;
    std::istringstream in(input);
    std::streambuf* old = std::cin.rdbuf(in.rdbuf());
    T* item = new T();
    item->create_item();
    std::cin.rdbuf(old);
    return item;
}

Book* makeBook(const std::string& title) {
    return makeItem<Book>(title + "\nAuthor\n100\n");
}

} // namespace

// ---------------- copies and IDs ----------------

TEST(CopiesTest, CopyNumbersCountUpAndAreNotReused) {
    Book* b = makeBook("Dune");
    EXPECT_EQ(b->addCopy(), 1);
    EXPECT_EQ(b->addCopy(), 2);
    EXPECT_TRUE(b->eraseCopy(2));
    EXPECT_EQ(b->addCopy(), 3);
    EXPECT_EQ(b->copyCount(), 2);
    EXPECT_EQ(b->countAvailable(), 2);
    delete b;
}

TEST(CatalogIdTest, AssignsNextIdPerTypeAndPlatform) {
    Catalog catalog;
    EXPECT_EQ(catalog.addItemToCatalog(makeBook("A")), 10001);
    EXPECT_EQ(catalog.addItemToCatalog(makeBook("B")), 10002);
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Audiobook>("Audio\nAu\nNar\n60\n")), 20001);
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Game\nE\nPS4\n")), 32001);
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Game\nE\nSwitch\n")), 36001);   // same title -> same serial
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Other\nE\nPS4\n")), 32002);    // new title -> next serial
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Game\nE\nPS4\n")), 32001);     // same title + platform -> copy
    EXPECT_EQ(catalog.getItem(32001)->copyCount(), 2);
}

TEST(CatalogIdTest, NewTitleStartsWithOneCopyAndCopiesCanBeAdded) {
    Catalog catalog;
    int id = catalog.addItemToCatalog(makeBook("Dune"));
    EXPECT_EQ(catalog.getItem(id)->copyCount(), 1);
    EXPECT_EQ(catalog.addCopy(id, 0), 2);
    EXPECT_EQ(catalog.getItem(id)->copyCount(), 2);
    EXPECT_EQ(catalog.addCopy(19999, 0), 0);          // no such title
}

TEST(CatalogIdTest, GetItemDoesNotInsertMissingIds) {
    Catalog catalog;
    EXPECT_EQ(catalog.getItem(12345), nullptr);
    EXPECT_FALSE(catalog.isValidItemId(12345));
}

Patron makePatron(const std::string& name, int id) {
    return Patron(id, name, name + "@example.com", "password");
}

// ---------------- top N of the queue are eligible ----------------

class TwoCopyFixture : public ::testing::Test {
protected:
    QuietOutput quiet;
    Catalog catalog;
    Patron p1 = makePatron("P1", 1), p2 = makePatron("P2", 2), p3 = makePatron("P3", 3),
           p4 = makePatron("P4", 4), p5 = makePatron("P5", 5);
    int id = 0;
    Item* dune = nullptr;

    void SetUp() override {
        id = catalog.addItemToCatalog(makeBook("Dune"));     // 10001-1
        catalog.addCopy(id, 0);                              // 10001-2
        dune = catalog.getItem(id);
    }
};

TEST_F(TwoCopyFixture, CheckoutUsesBothCopiesThenQueues) {
    catalog.checkout(&p1, id, 1);           // due day 15
    catalog.checkout(&p2, id, 5);           // due day 19
    EXPECT_EQ(dune->countAvailable(), 0);
    EXPECT_TRUE(p1.hasBorrowed("10001-1"));
    EXPECT_TRUE(p2.hasBorrowed("10001-2"));

    catalog.checkout(&p3, id, 5);           // no copy -> hold
    catalog.checkout(&p4, id, 5);
    catalog.checkout(&p5, id, 5);
    EXPECT_EQ(dune->queuePosition(&p3), 0);
    EXPECT_EQ(dune->queuePosition(&p5), 2);
}

TEST_F(TwoCopyFixture, PatronCannotBorrowTwoCopies) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p1, id, 1);
    EXPECT_EQ(dune->countAvailable(), 1);
}

TEST_F(TwoCopyFixture, TwoReturnsMakeTopTwoEligible) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);
    catalog.checkout(&p3, id, 1);
    catalog.checkout(&p4, id, 1);
    catalog.checkout(&p5, id, 1);

    catalog.returnCopy(&p1, "10001-1", 3);
    catalog.returnCopy(&p2, "10001-2", 3);

    EXPECT_TRUE(dune->isEligible(&p3));
    EXPECT_TRUE(dune->isEligible(&p4));
    EXPECT_FALSE(dune->isEligible(&p5));
    EXPECT_EQ(dune->pickupDeadlineFor(&p4), 3 + ids::HOLD_PICKUP_DAYS);
    EXPECT_EQ(dune->pickupDeadlineFor(&p5), 0);

    // Second in line can pick up before first; either copy is fine
    catalog.checkout(&p4, id, 4);
    EXPECT_FALSE(dune->checkHold(&p4));
    EXPECT_TRUE(dune->isEligible(&p3));

    // Third in line still cannot jump ahead
    catalog.checkout(&p5, id, 4);
    EXPECT_FALSE(dune->patronHasCopy(&p5));
}

TEST_F(TwoCopyFixture, WalkInCannotTakeCopyReservedForLine) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);
    catalog.checkout(&p3, id, 1);           // waiting
    catalog.returnCopy(&p1, "10001-1", 2);  // 1 available, 1 waiting
    catalog.checkout(&p4, id, 2);           // walk-in: must queue
    EXPECT_FALSE(dune->patronHasCopy(&p4));
    EXPECT_EQ(dune->queuePosition(&p4), 1);
}

TEST_F(TwoCopyFixture, NewCopyMakesNextInLineEligible) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);
    catalog.checkout(&p3, id, 1);           // waiting
    EXPECT_EQ(catalog.addCopy(id, 2), 3);
    EXPECT_TRUE(dune->isEligible(&p3));
    EXPECT_EQ(dune->pickupDeadlineFor(&p3), 2 + ids::HOLD_PICKUP_DAYS);
}

TEST_F(TwoCopyFixture, ReturnRequiresTheBorrowedCopy) {
    catalog.checkout(&p1, id, 1);
    EXPECT_FALSE(catalog.returnCopy(&p2, "10001-1", 2));   // not p2's copy
    EXPECT_FALSE(catalog.returnCopy(&p1, "10001", 2));     // needs the copy number
    EXPECT_TRUE(catalog.returnCopy(&p1, "10001-1", 2));
    EXPECT_EQ(dune->countAvailable(), 2);
}

// ---------------- removing removes one copy ----------------

TEST_F(TwoCopyFixture, RemovingACopyKeepsTheTitle) {
    EXPECT_EQ(catalog.removeCopy("10001-2", 1), Catalog::RemoveResult::Removed);
    EXPECT_TRUE(catalog.isValidItemId(id));
    EXPECT_EQ(dune->copyCount(), 1);
    EXPECT_EQ(catalog.removeCopy("10001", 1), Catalog::RemoveResult::InvalidId);   // needs copy number
    EXPECT_EQ(catalog.removeCopy("10001-9", 1), Catalog::RemoveResult::NoSuchCopy);
}

TEST_F(TwoCopyFixture, CannotRemoveCheckedOutCopy) {
    catalog.checkout(&p1, id, 1);
    EXPECT_EQ(catalog.removeCopy("10001-1", 1), Catalog::RemoveResult::CheckedOut);
    EXPECT_EQ(dune->copyCount(), 2);
}

TEST_F(TwoCopyFixture, RemovingACopyShrinksEligibility) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);
    catalog.checkout(&p3, id, 1);
    catalog.checkout(&p4, id, 1);
    catalog.returnCopy(&p1, "10001-1", 2);
    catalog.returnCopy(&p2, "10001-2", 2);
    ASSERT_TRUE(dune->isEligible(&p4));

    catalog.removeCopy("10001-2", 3);
    EXPECT_TRUE(dune->isEligible(&p3));
    EXPECT_FALSE(dune->isEligible(&p4));
    EXPECT_EQ(dune->pickupDeadlineFor(&p4), 0);
}

TEST_F(TwoCopyFixture, LastCopyWithHoldsNeedsConfirmThenRemovesTitle) {
    catalog.removeCopy("10001-2", 1);
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);           // waiting
    catalog.returnCopy(&p1, "10001-1", 2);  // p2 eligible

    EXPECT_EQ(catalog.removeCopy("10001-1", 2), Catalog::RemoveResult::NeedsConfirm);
    EXPECT_EQ(catalog.removeCopy("10001-1", 2, true), Catalog::RemoveResult::TitleRemoved);
    EXPECT_EQ(catalog.getItem(id), nullptr);
}

TEST_F(TwoCopyFixture, LostCopyIsRemovedFromBorrower) {
    catalog.checkout(&p1, id, 1);
    EXPECT_EQ(catalog.removeCopy("10001-1", 2, true), Catalog::RemoveResult::Removed);
    EXPECT_FALSE(p1.hasBorrowed("10001-1"));
    EXPECT_EQ(dune->copyCount(), 1);
}

TEST_F(TwoCopyFixture, LibrarianMenuRemovesOneCopy) {
    std::istringstream in("10001-2\n");
    std::streambuf* old = std::cin.rdbuf(in.rdbuf());
    catalog.removeItem(1);
    std::cin.rdbuf(old);
    EXPECT_EQ(dune->copyCount(), 1);
    EXPECT_TRUE(catalog.isValidItemId(id));
}

TEST_F(TwoCopyFixture, LibrarianMenuAsksBeforeRemovingLastCopyWithHolds) {
    catalog.removeCopy("10001-2", 1);
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);           // waiting
    catalog.returnCopy(&p1, "10001-1", 2);

    std::istringstream no("10001-1\nn\n");
    std::streambuf* old = std::cin.rdbuf(no.rdbuf());
    catalog.removeItem(2);
    std::cin.rdbuf(old);
    EXPECT_NE(catalog.getItem(id), nullptr);

    std::istringstream yes("10001-1\ny\n");
    old = std::cin.rdbuf(yes.rdbuf());
    catalog.removeItem(2);
    std::cin.rdbuf(old);
    EXPECT_EQ(catalog.getItem(id), nullptr);
}

// ---------------- wait time split between copies ----------------

TEST_F(TwoCopyFixture, WaitTimeAlternatesBetweenCopies) {
    catalog.checkout(&p1, id, 1);           // due 15
    catalog.checkout(&p2, id, 5);           // due 19
    int today = 5;
    EXPECT_EQ(dune->estimateWait(0, today), 10);                         // day-15 return
    EXPECT_EQ(dune->estimateWait(1, today), 14);                         // day-19 return
    EXPECT_EQ(dune->estimateWait(2, today), 10 + ids::LOAN_DAYS);        // day-15 copy, next round
    EXPECT_EQ(dune->availabilityText(today), "0 of 2 available, next copy in ~10 days");
}

TEST(WaitTimeTest, OneCopyWaitsFullRounds) {
    QuietOutput quiet;
    Catalog catalog;
    Patron a = makePatron("A", 1);
    int id = catalog.addItemToCatalog(makeBook("Solo"));
    catalog.checkout(&a, id, 1);            // due 15
    Item* item = catalog.getItem(id);
    EXPECT_EQ(item->estimateWait(0, 1), 14);
    EXPECT_EQ(item->estimateWait(2, 1), 14 + 2 * ids::LOAN_DAYS);
}

TEST_F(TwoCopyFixture, ShortNameShowsCheckedOutAndWaitlist) {
    catalog.checkout(&p1, id, 1);
    catalog.checkout(&p2, id, 1);
    EXPECT_EQ(dune->display_short_name(), "Dune | Checked Out");
    catalog.checkout(&p3, id, 1);
    EXPECT_EQ(dune->display_short_name(), "Dune | Has Waitlist");
    EXPECT_EQ(dune->display_short_name(&p1), "Dune | Borrowed");
    EXPECT_EQ(dune->display_short_name(&p3), "Dune | On Hold");
}
// ---------------- game serials follow the title across platforms ----------------

TEST(GameSerialTest, NewPlatformReusesTheTitlesSerial) {
    Catalog catalog;
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Hollow Knight\nE10+\nSwitch\n")), 36001);
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Grand Theft Auto VI\nM\nPS5\n")), 33002);
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("hollow   KNIGHT\nE10+\nPS5\n")), 33001);   // case/spaces ignored
    EXPECT_EQ(catalog.addItemToCatalog(makeItem<Game>("Celeste\nE10+\nPC\n")), 31003);           // next unused serial anywhere
}

TEST(GameSerialTest, CsvRowWithWrongSerialIsSkipped) {
    std::ostringstream errSink;
    std::streambuf* oldErr = std::cerr.rdbuf(errSink.rdbuf());
    Catalog catalog;
    EXPECT_EQ(catalog.addItemToCatalog(new Game("36001", "Hollow Knight", "", "Switch", "", "", 0), "36001"), "36001-1");
    EXPECT_EQ(catalog.addItemToCatalog(new Game("33002", "GTA VI", "", "PS5", "", "", 0), "33002"), "33002-1");
    // 002 already belongs to GTA VI
    EXPECT_EQ(catalog.addItemToCatalog(new Game("36002", "Zelda", "", "Switch", "", "", 0), "36002"), "");
    // Hollow Knight already uses 001
    EXPECT_EQ(catalog.addItemToCatalog(new Game("32005", "Hollow Knight", "", "PS4", "", "", 0), "32005"), "");
    // correct serial on a new platform is fine
    EXPECT_EQ(catalog.addItemToCatalog(new Game("32001", "Hollow Knight", "", "PS4", "", "", 0), "32001"), "32001-1");
    std::cerr.rdbuf(oldErr);
    EXPECT_EQ(catalog.getItem(36002), nullptr);
}