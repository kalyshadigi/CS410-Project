#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "Book.h"
#include "Catalog.h"
#include "Clock.h"
#include "Game.h"
#include "Item.h"
#include "Patron.h"

namespace {

// Minimal concrete Item subclass for isolated unit tests if Book/Audiobook/Game
// constructors aren't fixed yet; replace with Book/Audiobook/Game once wired.
class StubItem : public Item {
private:
    std::string details;

public:
    StubItem(const std::string& itemId, const std::string& itemTitle, const std::string& info = "")
        : Item(itemId, itemTitle), details(info) {}

    int idPrefix() const override { return 0; }   // 0 = skip the type/platform ID check

    std::string display_item() const override {
        return title + (details.empty() ? "" : " - " + details);
    }

    void create_item() override {
        if (id == 0) id = 19999;
        if (title.empty()) title = "Untitled Stub";
    }
};

std::string writeTempFile(const std::string& path, const std::string& contents) {
    std::ofstream out(path);
    out << contents;
    out.close();
    return path;
}

} // namespace

class CatalogTestFixture : public ::testing::Test {
protected:
    std::string booksCsvPath = "test_books_temp.csv";
    std::string audiobooksCsvPath = "test_audiobooks_temp.csv";
    std::string gamesCsvPath = "test_games_temp.csv";

    void SetUp() override {
        writeTempFile(
            booksCsvPath,
            "ID,ISBN,title,author,format,genre,series,volume,pages\n"
            "10001-1,978-0142437247,Moby Dick,Herman Melville,Novel,Adventure Fiction;Epic,,0,720\n"
            "10001-2,978-0142437247,Moby Dick,Herman Melville,Novel,Adventure Fiction;Epic,,0,720\n"
            "10002,978-1569319017,One Piece Vol. 1,Eiichiro Oda,Manga,Action;Adventure,One Piece,1,216\n"
        );

        writeTempFile(
            audiobooksCsvPath,
            "ID,title,author,narrator,genre,series,volume,lengthMinutes\n"
            "20001,Old Man's War,John Scalzi,William Dufris,Sci-Fi;Adventure;Space Opera,Old Man's War,1,595\n"
        );

        writeTempFile(
            gamesCsvPath,
            "ID,title,developer,platform,rating,genre,releaseYear\n"
            "36001,Hollow Knight,Team Cherry,Switch,E10+,Metroidvania;Action,2018\n"
        );
    }

    void TearDown() override {
        std::remove(booksCsvPath.c_str());
        std::remove(audiobooksCsvPath.c_str());
        std::remove(gamesCsvPath.c_str());
    }
};

TEST_F(CatalogTestFixture, GetItemDoesNotInsertMissingId) {
    Catalog catalog;

    EXPECT_FALSE(catalog.isValidItemId("nonexistent-id"));
    EXPECT_EQ(catalog.getItem("nonexistent-id"), nullptr);
    EXPECT_FALSE(catalog.isValidItemId("nonexistent-id"));
}

TEST_F(CatalogTestFixture, LoadsBooksIncludingMobyDickCopies) {
    Catalog catalog;
    catalog.loadFromCsv(booksCsvPath, "books");

    EXPECT_TRUE(catalog.isValidItemId("10001-1"));
    EXPECT_TRUE(catalog.isValidItemId("10001-2"));
    EXPECT_TRUE(catalog.isValidItemId("10002"));

    // Rows with the same base ID are copies of ONE title
    Item* copy1 = catalog.getItem("10001-1");
    Item* copy2 = catalog.getItem("10001-2");
    ASSERT_NE(copy1, nullptr);
    ASSERT_NE(copy2, nullptr);
    EXPECT_EQ(copy1, copy2);
    EXPECT_EQ(copy1->getId(), 10001);
    EXPECT_EQ(copy1->copyCount(), 2);
    EXPECT_EQ(copy1->getTitle(), "Moby Dick");
    EXPECT_FALSE(catalog.isValidItemId("10001-3"));
    EXPECT_EQ(catalog.getItem("10002")->copyCount(), 1);   // no suffix -> copy 1
}

TEST_F(CatalogTestFixture, LoadsAudiobooksAndGames) {
    Catalog catalog;
    catalog.loadFromCsv(audiobooksCsvPath, "audiobooks");
    catalog.loadFromCsv(gamesCsvPath, "games");

    EXPECT_TRUE(catalog.isValidItemId("20001"));
    EXPECT_TRUE(catalog.isValidItemId("36001"));

    Item* bookAudio = catalog.getItem("20001");
    Item* game = catalog.getItem("36001");
    ASSERT_NE(bookAudio, nullptr);
    ASSERT_NE(game, nullptr);
    EXPECT_EQ(bookAudio->getTitle(), "Old Man's War");
    EXPECT_EQ(game->getTitle(), "Hollow Knight");
}

TEST(ItemHoldQueueTest, HoldQueueOrderAndClear) {
    StubItem item("10001-1", "Moby Dick");
    Patron p1(1, "Alice", "alice@example.com", "pw1");
    Patron p2(2, "Bob", "bob@example.com", "pw2");

    EXPECT_FALSE(item.hasHolds());
    EXPECT_EQ(item.nextHold(), nullptr);

    item.addHold(&p1);
    item.addHold(&p2);
    EXPECT_TRUE(item.hasHolds());
    EXPECT_TRUE(item.isNextHold(&p1));
    EXPECT_FALSE(item.isNextHold(&p2));

    EXPECT_EQ(item.nextHold(), &p1);
    EXPECT_TRUE(item.isNextHold(&p2));

    item.clearHolds();
    EXPECT_FALSE(item.hasHolds());
    EXPECT_EQ(item.nextHold(), nullptr);
}

TEST(CatalogRemovalTest, RemovesItemFromPatronBorrowedAndHoldsLists) {
    std::ostringstream quiet;
    std::streambuf* oldCout = std::cout.rdbuf(quiet.rdbuf());

    Catalog catalog;
    Patron alice(1, "Alice", "alice@example.com", "pw1");
    Patron bob(2, "Bob", "bob@example.com", "pw2");

    Item* moby = new StubItem("10001-1", "Moby Dick");
    catalog.addItemToCatalog(moby, "10001-1");

    // Alice borrows the only copy; Bob joins the hold queue
    catalog.checkout(&alice, 10001, 1);
    catalog.checkout(&bob, 10001, 1);
    ASSERT_TRUE(moby->checkHold(&bob));

    // A checked-out copy can't be removed by the librarian
    std::istringstream refused("10001-1\n");
    std::streambuf* oldCin = std::cin.rdbuf(refused.rdbuf());
    catalog.removeItem(1);
    std::cin.rdbuf(oldCin);
    EXPECT_TRUE(catalog.isValidItemId("10001-1"));

    // Once returned, removing the last copy (and confirming) clears Bob's hold too
    catalog.returnCopy(&alice, "10001-1", 2);
    std::istringstream confirmed("10001-1\ny\n");
    oldCin = std::cin.rdbuf(confirmed.rdbuf());
    catalog.removeItem(2);
    std::cin.rdbuf(oldCin);
    std::cout.rdbuf(oldCout);

    EXPECT_FALSE(catalog.isValidItemId("10001-1"));
    EXPECT_EQ(catalog.getItem("10001-1"), nullptr);
    EXPECT_FALSE(alice.hasBorrowed("10001-1"));
    EXPECT_FALSE(bob.removeHold(10001));         // already gone from Bob's hold list
}

TEST_F(CatalogTestFixture, RejectsIdThatDoesNotMatchType) {
    std::ostringstream errSink;
    std::streambuf* oldErr = std::cerr.rdbuf(errSink.rdbuf());
    Catalog catalog;
    // a book row with an audiobook ID, and a PS5 game with a PS4 ID
    EXPECT_EQ(catalog.addItemToCatalog(new Book("20001", "", "X", "", "", "", "", 0, 0), "20001"), "");
    EXPECT_EQ(catalog.addItemToCatalog(new Game("32001", "G", "", "PS5", "", "", 0), "32001"), "");
    std::cerr.rdbuf(oldErr);
}

TEST(CatalogClockTest, MissedPickupPassesToNextInLine) {
    std::ostringstream quiet;
    std::streambuf* oldCout = std::cout.rdbuf(quiet.rdbuf());

    Catalog catalog;
    Patron a(1, "A", "a@example.com", "pw"), b(2, "B", "b@example.com", "pw"), c(3, "C", "c@example.com", "pw");
    Item* moby = new StubItem("10001-1", "Moby Dick");
    catalog.addItemToCatalog(moby, "10001-1");

    catalog.checkout(&a, 10001, 1);
    catalog.checkout(&b, 10001, 1);              // waiting
    catalog.checkout(&c, 10001, 1);              // waiting
    catalog.returnCopy(&a, "10001-1", 2);        // b eligible until day 9

    catalog.processExpiredHolds(9);
    EXPECT_TRUE(moby->checkHold(&b));
    catalog.processExpiredHolds(10);
    std::cout.rdbuf(oldCout);

    EXPECT_FALSE(moby->checkHold(&b));
    EXPECT_TRUE(moby->isEligible(&c));
    EXPECT_EQ(moby->pickupDeadlineFor(&c), 17);
}

TEST(ClockFeeTest, DueDaysAndFines) {
    Clock clock;                                 // starts on day 1
    EXPECT_EQ(clock.calculateDueDay(14), 15);
    EXPECT_EQ(clock.calculateHoldPickupDueDate(7), 8);
    clock.increment(19);                         // day 20
    EXPECT_EQ(clock.daysOverdue(15), 5);
    EXPECT_EQ(clock.daysOverdue(25), 0);
    EXPECT_DOUBLE_EQ(clock.calculateFine(15, 0.25), 1.25);
}

TEST_F(CatalogTestFixture, SaveKeepsCopiesAndGameIds) {
    namespace fs = std::filesystem;
    const std::string dir = "test_save_tmp";
    fs::remove_all(dir);
    fs::create_directories(dir);
    fs::copy_file(booksCsvPath, dir + "/Books.csv");
    fs::copy_file(audiobooksCsvPath, dir + "/Audiobooks.csv");
    fs::copy_file(gamesCsvPath, dir + "/Game.csv");

    std::ostringstream quiet;
    std::streambuf* oldCout = std::cout.rdbuf(quiet.rdbuf());
    {
        Catalog first;
        first.loadAllCatalogCsvs(dir);
        first.addCopy(10001, 0);                         // 10001-3
        first.removeCopy("10001-1", 0);                  // leaves copies 2 and 3
        ASSERT_TRUE(first.saveAllCatalogCsvs());
    }
    Catalog second;
    second.loadAllCatalogCsvs(dir);
    std::cout.rdbuf(oldCout);

    Item* moby = second.getItem("10001");
    ASSERT_NE(moby, nullptr);
    EXPECT_EQ(moby->copyCount(), 2);
    EXPECT_FALSE(second.isValidItemId("10001-1"));
    EXPECT_TRUE(second.isValidItemId("10001-2"));
    EXPECT_TRUE(second.isValidItemId("10001-3"));
    EXPECT_EQ(second.getItem("36001")->getTitle(), "Hollow Knight");
    EXPECT_EQ(second.getItem("20001")->getTitle(), "Old Man's War");
    fs::remove_all(dir);
}

TEST(CatalogSaveTest, RefusesToSaveBeforeLoading) {
    std::ostringstream errSink;
    std::streambuf* oldErr = std::cerr.rdbuf(errSink.rdbuf());
    Catalog catalog;
    EXPECT_FALSE(catalog.saveAllCatalogCsvs("test_never_written"));
    std::cerr.rdbuf(oldErr);
    EXPECT_FALSE(std::filesystem::exists("test_never_written"));
}

TEST_F(CatalogTestFixture, SearchIgnoresCaseAndSortsById) {
    Catalog catalog;
    std::ostringstream out;
    std::streambuf* oldCout = std::cout.rdbuf(out.rdbuf());
    catalog.loadFromCsv(booksCsvPath, "books");     // 10001 Moby Dick, 10002 One Piece Vol. 1
    std::istringstream in("O\n\n");                 // capital O matches both titles
    std::streambuf* oldCin = std::cin.rdbuf(in.rdbuf());
    catalog.search();
    std::cin.rdbuf(oldCin);
    std::cout.rdbuf(oldCout);

    std::string text = out.str();
    size_t moby = text.find("1. [10001] Moby Dick");
    size_t piece = text.find("2. [10002] One Piece Vol. ...");   // 16 chars, so cut to 15 + "..."
    EXPECT_NE(moby, std::string::npos);
    EXPECT_NE(piece, std::string::npos);
    EXPECT_LT(moby, piece);
}

TEST(SearchMatchTest, MatchesWithoutCase) {
    StubItem item("10001-1", "Moby Dick");
    EXPECT_TRUE(item.matchesSearch("moby"));
    EXPECT_TRUE(item.matchesSearch("DICK"));
    EXPECT_TRUE(item.matchesSearch("by d"));
    EXPECT_FALSE(item.matchesSearch("whale"));
}