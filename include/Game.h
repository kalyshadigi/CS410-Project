#ifndef GAME_H
#define GAME_H

#include "Item.h"
#include "IdUtils.h"

class Game : public Item {
private:
    std::string rating;
    std::string platform;

public:
    int idPrefix() const override {return 30 + ids::platformFromName(platform);}
    void create_item() override;
    std::string display_item() const override;

};

#endif