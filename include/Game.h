#ifndef GAME_H
#define GAME_H

#include "Item.h"
#include "IdUtils.h"

class Game : public Item {
        friend class Catalog;
private:
    std::string rating;
    std::string platform;
    std::string developer;
    std::string genre;
    int releaseYear = 0;
 
 public:
    Game() = default;
    /** CSV columns: ID,title,developer,platform,rating,genre,releaseYear */
    Game(const std::string& id, const std::string& title, const std::string& developer,
         const std::string& platform, const std::string& rating, const std::string& genre,
         int releaseYear)
        : Item(id, title), rating(rating), platform(platform), developer(developer),
          genre(genre), releaseYear(releaseYear) {}
    int idPrefix() const override {return 30 + ids::platformFromName(platform);}
    void create_item() override;
    std::string display_item() const override;

};

#endif