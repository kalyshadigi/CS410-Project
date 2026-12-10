#ifndef AUDIOBOOK_H
#define AUDIOBOOK_H

#include "Item.h"

class Audiobook : public Item {
    friend class Catalog;
private:
    std::string author, narrator, series;
    int volume = 0;
    int duration = 0;


public:
    void create_item() override;
    std::string display_item() const override;
};

#endif