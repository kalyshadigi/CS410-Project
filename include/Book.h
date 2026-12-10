#ifndef BOOK_H
#define BOOK_H

#include "Item.h"

class Book : public Item {
    friend class Catalog;
private:
    std::string author;
    int pages = 0; // should this be included?  same with everything commented out below
    std::string isbn;
    std::string format;
     std::string genre;

    std::string series;
    int volume = 0;
 
 public:
    Book() = default;
    /** CSV columns: ID,ISBN,title,author,format,genre,series,volume,pages */
    Book(const std::string& id, const std::string& isbn, const std::string& title,
         const std::string& author, const std::string& format, const std::string& genre,
         const std::string& series, int volume, int pages)
        : Item(id, title), author(author), pages(pages), isbn(isbn), format(format),
          genre(genre), series(series), volume(volume) {}

    int idPrefix() const override {return 1;}
    void create_item() override;
    std::string display_item() const override;

};

#endif