#ifndef GAME_H
#define GAME_H

#include "Item.h"

class Game : public Item {
    friend class Catalog;
private:
    std::string rating, developer, platform;
    int releaseYear = 0;

public:
    void create_item() override;
    std::string display_item() const override;

};

#endif