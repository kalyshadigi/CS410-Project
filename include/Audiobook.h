#ifndef AUDIOBOOK_H
#define AUDIOBOOK_H

#include "Item.h"

class Audiobook : public Item {
        friend class Catalog;
private:
    std::string author;
    std::string narrator;
    int duration = 0;   // minutes
    std::string genres;
    std::string series;
    int volume = 0;
 
 public:
    Audiobook() = default;
    /** CSV columns: ID,title,author,narrator,genres,series,volume,lengthMinutes */
    Audiobook(const std::string& id, const std::string& title, const std::string& author,
              const std::string& narrator, const std::string& genres, const std::string& series,
              int volume, int lengthMinutes)
        : Item(id, title), author(author), narrator(narrator), duration(lengthMinutes),
          genres(genres), series(series), volume(volume) {}



public:
    int idPrefix() const override {return 2;}
    void create_item() override;
    std::string display_item() const override;
};

#endif