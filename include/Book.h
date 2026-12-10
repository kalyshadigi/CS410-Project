#ifndef BOOK_H
#define BOOK_H

#include "Item.h"

class Book : public Item {
    friend class Catalog;
private:
    std::string author, isbn, format, series;
    int pages = 0;
    int volume = 0;

public:
    int getPages() const { return pages; }
    int getVolume() const { return volume; }

    void create_item() override;
    std::string display_item() const override;

};

#endif