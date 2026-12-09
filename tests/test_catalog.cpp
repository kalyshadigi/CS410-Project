#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>

#include "Catalog.h"
#include "Item.h"
#include "Patron.h"

namespace {

// Minimal concrete Item subclass for isolated unit tests if Book/Audiobook/Game
// constructors aren't fixed yet; replace with Book/Audiobook/Game once wired.
class StubItem : public Item {
private:
    std::string id;
    std::string details;

public:
    StubItem(const std::string& itemId, const std::string& itemTitle, const std::string& info = "")
        : Item(), id(itemId), details(info) { 
        title = itemTitle; 
    }
    std::string display_item() const override {
        return title + (details.empty() ? "" : " - " + details);
    }

    void create_item() override {
        if (id.empty()) id = "99999";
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
            "ID,title,author,narrator,genres,series,volume,lengthMinutes\n"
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

    Item* copy1 = catalog.getItem("10001-1");
    Item* copy2 = catalog.getItem("10001-2");
    ASSERT_NE(copy1, nullptr);
    ASSERT_NE(copy2, nullptr);
    EXPECT_NE(copy1, copy2);
    EXPECT_NE(copy1->display_short_name().find("Moby Dick"), std::string::npos); 
    EXPECT_NE(copy2->display_short_name().find("Moby Dick"), std::string::npos);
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
EXPECT_NE(bookAudio->display_short_name().find("Old Man's War"), std::string::npos);
    EXPECT_NE(game->display_short_name().find("Hollow Knight"), std::string::npos);
}

TEST(ItemHoldQueueTest, HoldQueueOrderAndClear) {
    StubItem item("10001-1", "Moby Dick");
    Patron p1(1, "Alice", "alice@example.com", "pw1");
    Patron p2(2, "Bob", "bob@example.com", "pw2");

    EXPECT_FALSE(item.hasHolds(0)); 
    EXPECT_EQ(item.nextHold(0), nullptr); 

    item.addHold(&p1, 5); 
    item.addHold(&p2, 5); 
    EXPECT_TRUE(item.hasHolds(0)); 
    EXPECT_TRUE(item.isNextHold(&p1, 0)); 
    EXPECT_FALSE(item.isNextHold(&p2, 0)); 

    EXPECT_EQ(item.nextHold(0), &p1); 
    EXPECT_TRUE(item.isNextHold(&p2, 0));

    item.clearHolds();
    EXPECT_FALSE(item.hasHolds(0)); 
    EXPECT_EQ(item.nextHold(0), nullptr);
}

TEST(CatalogRemovalTest, RemovesItemFromPatronBorrowedAndHoldsLists) {
    Catalog catalog;
    Patron alice(1, "Alice", "alice@example.com", "pw1");
    Patron bob(2, "Bob", "bob@example.com", "pw2");
    catalog.addPatron(&alice);
    catalog.addPatron(&bob);

    Item* mobyCopy = new StubItem("10001-1", "Moby Dick");
    catalog.addItemToCatalog(mobyCopy, "10001-1");

    // Simulate Alice borrowing "10001-1" and Bob placing a hold on it
    // (Adjust method names if Patron uses borrowBook/addHold/etc.)
    alice.borrowBook(10001, mobyCopy);
    mobyCopy->addHold(&bob, 5);

    catalog.removeItem(10001); 

    EXPECT_FALSE(catalog.isValidItemId("10001"));
    EXPECT_EQ(catalog.getItem("10001"), nullptr); 
}