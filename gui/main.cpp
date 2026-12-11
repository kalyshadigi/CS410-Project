// gui/main.cpp
// Desktop GUI for the Library Circulation and Hold Management System.
//
// Dear ImGui + GLFW + OpenGL3. Everything GUI-related lives in this one file;
// it drives the existing core classes (Library, Catalog, Item, Patron, ...)
// through their public, non-blocking functions only. Nothing in include/ or
// src/ is modified. Messages the core prints to std::cout / std::cerr are
// captured and shown in the status bar and the activity log.
//
// Usage:  library_gui [-u [users.csv]] [--root <project dir>]

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_stdlib.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "Audiobook.h"
#include "Book.h"
#include "Catalog.h"
#include "Game.h"
#include "IdUtils.h"
#include "Librarian.h"
#include "Library.h"
#include "PasswordUtils.h"
#include "Patron.h"
#include "csv.h"

#ifndef LIBRARY_PROJECT_ROOT
#define LIBRARY_PROJECT_ROOT "."
#endif

namespace fs = std::filesystem;

namespace {

// Patron::LOST_ITEM_FINE is private, and the CLI applies it inside its blocking
// menu. The only public way to charge a patron is addLateFee(days), so the fine
// is charged as (fine / daily rate) "days". Keep this in sync with Patron.h.
constexpr int kLostItemFine = 75;
static_assert(Patron::LATE_FEE_PER_DAY == 1.00,
              "kLostItemFine is charged through Patron::addLateFee(); revisit if the daily rate changes");

constexpr int kMinPasswordLength = 8;   // same rule as Library::createAccount
constexpr int kMaxAdvanceDays = 365;
constexpr std::size_t kMaxLogLines = 500;

const ImVec4 kColorOk{0.45f, 0.85f, 0.55f, 1.0f};
const ImVec4 kColorError{0.95f, 0.45f, 0.45f, 1.0f};
const ImVec4 kColorInfo{0.60f, 0.75f, 1.00f, 1.0f};
const ImVec4 kColorWarn{0.98f, 0.78f, 0.35f, 1.0f};

// ---------------------------------------------------------------------------
// Captures everything the core writes to std::cout / std::cerr
// ---------------------------------------------------------------------------
class LogBuffer : public std::streambuf {
public:
    explicit LogBuffer(std::streambuf* echo) : echo_(echo) {}

    const std::deque<std::string>& lines() const { return lines_; }
    std::size_t version() const { return version_; }

    /** Starts collecting the output of one user action */
    void beginCapture() {
        flushPending();
        captured_.clear();
        capturing_ = true;
    }

    /** @returns what was printed since beginCapture() */
    std::string endCapture() {
        flushPending();
        capturing_ = false;
        return captured_;
    }

protected:
    int overflow(int ch) override {
        if (ch == traits_type::eof()) return traits_type::not_eof(ch);
        put(static_cast<char>(ch));
        return ch;
    }

    std::streamsize xsputn(const char* s, std::streamsize n) override {
        for (std::streamsize i = 0; i < n; ++i) put(s[i]);
        return n;
    }

    int sync() override { return echo_ ? echo_->pubsync() : 0; }

private:
    void put(char c) {
        if (echo_) echo_->sputc(c);           // keep terminal output for debugging
        if (c == '\n') flushPending();
        else if (c != '\r') pending_ += c;
    }

    void flushPending() {
        std::size_t start = pending_.find_first_not_of(" \t");
        if (start != std::string::npos) {
            std::string line = pending_.substr(start);
            lines_.push_back(line);
            if (lines_.size() > kMaxLogLines) lines_.pop_front();
            ++version_;
            if (capturing_) {
                if (!captured_.empty()) captured_ += '\n';
                captured_ += line;
            }
        }
        pending_.clear();
    }

    std::streambuf* echo_;
    std::string pending_;
    std::deque<std::string> lines_;
    std::string captured_;
    bool capturing_ = false;
    std::size_t version_ = 0;
};

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
std::string toLower(std::string s) {
    for (char& c : s) c = ids::toLowerChar(c);
    return s;
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && ids::isSpaceChar(s[b])) ++b;
    while (e > b && ids::isSpaceChar(s[e - 1])) --e;
    return s.substr(b, e - b);
}

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

// Catalog CSVs are re-read with a plain comma split, so quotes/commas would corrupt them
bool unsafeForCatalogCsv(const std::string& s) {
    return s.find_first_of(",\"\r\n") != std::string::npos;
}

void wipe(std::string& secret) {
    if (!secret.empty()) sodium_memzero(&secret[0], secret.size());
    secret.clear();
}

const char* platformName(int platform) {
    static const char* names[] = {"?", "PC", "PS4", "PS5", "Xbox One", "Xbox Series", "Switch", "Switch 2", "Other"};
    return (platform >= 1 && platform <= 8) ? names[platform] : "?";
}

std::string typeLabel(const Item* item) {
    if (dynamic_cast<const Book*>(item)) return "Book";
    if (dynamic_cast<const Audiobook*>(item)) return "Audiobook";
    if (dynamic_cast<const Game*>(item)) return std::string("Game (") + platformName((item->getId() / 1000) % 10) + ")";
    return "Item";
}

/** "Available" / "Borrowed" / "On Hold" / ... from Item::display_short_name */
std::string statusFor(const Item* item, const Patron* patron) {
    std::string s = item->display_short_name(patron);
    std::size_t bar = s.rfind(" | ");
    return bar == std::string::npos ? s : s.substr(bar + 3);
}

struct Account {
    std::string name, email, hash, role;
};

std::vector<Account> readAccounts(const std::string& path) {
    std::vector<Account> out;
    csv::Rows rows;
    if (!csv::readFile(path, rows)) return out;
    for (const auto& r : rows) {
        if (r.size() == 4 && (r[3] == "patron" || r[3] == "librarian")) {
            out.push_back({r[0], r[1], r[2], r[3]});
        }
    }
    return out;
}

struct Loan {
    std::string copyId;
    int itemId = 0;
    std::string title;
    int dueDay = 0;
};

struct Hold {
    int itemId = 0;
    std::string title;
    bool ready = false;
    int pickupBy = 0;
    int position = 0;   // 0-based
    int waitDays = -1;
};

enum class Tone { Info, Ok, Error, Auto };

Tone classify(const std::string& text) {
    std::string t = toLower(text);
    if (contains(t, "success")) return Tone::Ok;
    if (contains(t, "not found") || contains(t, "invalid") || contains(t, "do not have") ||
        contains(t, "already has") || contains(t, "error") || contains(t, "could not") ||
        contains(t, "warning")) {
        return Tone::Error;
    }
    return Tone::Info;
}

ImVec4 colorFor(Tone tone) {
    switch (tone) {
        case Tone::Ok: return kColorOk;
        case Tone::Error: return kColorError;
        default: return kColorInfo;
    }
}

// ---------------------------------------------------------------------------
// The application
// ---------------------------------------------------------------------------
class GuiApp {
public:
    explicit GuiApp(LogBuffer& log) : log_(log) {}

    void load(const std::string& importFile) {
        log_.beginCapture();
        lib_.loadAccounts();
        lib_.loadCatalog();
        if (!importFile.empty()) {
            std::cout << "Importing users from " << importFile << '\n';
            lib_.importUsers(importFile);
        }
        std::string out = log_.endCapture();
        refresh();
        if (out.empty()) {
            setStatus("Loaded " + std::to_string(items_.size()) + " titles and " +
                          std::to_string(accounts_.size()) + " accounts.",
                      Tone::Info);
        } else {
            setStatus(out, classify(out));
        }
    }

    void frame() {
        if (dirty_) refresh();

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("##root", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

        drawHeader();
        drawStatus();
        ImGui::Separator();

        const float line = ImGui::GetFrameHeightWithSpacing();
        const float footer = line + (showLog_ ? line * 6.0f : 0.0f);
        if (ImGui::BeginChild("##body", ImVec2(0, -footer))) {
            if (!signedIn_) drawLogin();
            else if (isLibrarian_) drawLibrarian();
            else drawPatron();
        }
        ImGui::EndChild();

        drawLog();
        drawConfirmModal();
        ImGui::End();

        runPending();
    }

private:
    // ----- state -----
    LogBuffer& log_;
    Library lib_;
    std::vector<Item*> items_;        // valid for the current frame; refreshed after every action
    std::vector<Account> accounts_;
    bool dirty_ = true;
    std::vector<std::function<Tone()>> pending_;

    std::string status_;
    Tone tone_ = Tone::Info;

    bool signedIn_ = false;
    bool isLibrarian_ = false;
    std::string userName_, userEmail_;
    Patron* patron_ = nullptr;

    // login / create account
    std::string loginEmail_, loginPassword_;
    std::string newName_, newEmail_, newPassword_, newConfirm_;
    int newRole_ = 0;   // 0 patron, 1 librarian

    // catalog
    std::string search_;
    int kindFilter_ = 0;   // 0 all, 1 books, 2 audiobooks, 3 games
    bool availableOnly_ = false;
    int selectedId_ = 0;

    // circulation desk
    std::string deskPatronEmail_;
    std::string deskItemId_;

    // add item
    struct NewItemForm {
        int kind = 0;   // 0 book, 1 audiobook, 2 game
        std::string title, author, isbn, format, genre, series, narrator, developer, rating;
        int pages = 0, volume = 0, minutes = 0, year = 2024, platform = 0;
    } form_;

    // fees
    double payAmount_ = 0.0;

    // misc
    int advanceBy_ = 1;
    bool showLog_ = true;
    std::size_t seenLogVersion_ = 0;

    struct Confirm {
        enum class Kind { None, RemoveLastCopy, ReportLost } kind = Kind::None;
        std::string copyId;
        std::string message;
        bool requestOpen = false;
    } confirm_;

    // ----- infrastructure -----
    int today() const { return lib_.clock->getDay(); }

    void setStatus(std::string text, Tone tone) {
        status_ = std::move(text);
        tone_ = tone;
    }

    /** Actions run after the frame is drawn so no Item* is used after it is deleted */
    void queue(std::function<Tone()> action) { pending_.push_back(std::move(action)); }

    void runPending() {
        if (pending_.empty()) return;
        auto work = std::move(pending_);
        pending_.clear();
        for (auto& action : work) {
            log_.beginCapture();
            Tone tone = action();
            std::string out = log_.endCapture();
            if (!out.empty()) setStatus(out, tone == Tone::Auto ? classify(out) : tone);
        }
        dirty_ = true;
    }

    void refresh() {
        items_.clear();
        for (int prefix : {1, 2, 31, 32, 33, 34, 35, 36, 37, 38}) {
            int low = 0, high = 0;
            if (!ids::rangeFor(prefix, low, high)) continue;
            for (int id = low; id <= high; ++id) {
                if (Item* item = lib_.catalog->getItem(id)) items_.push_back(item);
            }
        }
        accounts_ = readAccounts(lib_.accountsPath);
        if (selectedId_ != 0 && lib_.catalog->getItem(selectedId_) == nullptr) selectedId_ = 0;
        dirty_ = false;
    }

    void saveCatalog() {
        if (!lib_.catalog->saveAllCatalogCsvs()) std::cout << "Warning: the change was not saved to disk.\n";
    }

    std::vector<Loan> loansOf(const Patron* p) const {
        std::vector<Loan> out;
        for (const Item* item : items_) {
            for (const Copy& c : item->getCopies()) {
                if (c.status == CopyStatus::CHECKED_OUT && c.borrower == p) {
                    out.push_back({ids::formatCopyId(item->getId(), c.copyNum), item->getId(), item->getTitle(), c.dueDay});
                }
            }
        }
        return out;
    }

    std::vector<Hold> holdsOf(const Patron* p) const {
        std::vector<Hold> out;
        for (const Item* item : items_) {
            if (!item->checkHold(p)) continue;
            Hold h;
            h.itemId = item->getId();
            h.title = item->getTitle();
            h.position = item->queuePosition(p);
            h.ready = item->isEligible(p);
            h.pickupBy = item->pickupDeadlineFor(p);
            h.waitDays = item->estimateWait(h.position, today());
            out.push_back(h);
        }
        return out;
    }

    std::vector<Patron*> patrons() const {
        std::vector<Patron*> out;
        for (const Account& a : accounts_) {
            if (a.role != "patron") continue;
            if (Patron* p = lib_.getPatron(a.email)) out.push_back(p);
        }
        std::sort(out.begin(), out.end(),
                  [](const Patron* a, const Patron* b) { return a->getUserName() < b->getUserName(); });
        return out;
    }

    bool matchesFilters(Item* item) const {
        if (kindFilter_ == 1 && !dynamic_cast<Book*>(item)) return false;
        if (kindFilter_ == 2 && !dynamic_cast<Audiobook*>(item)) return false;
        if (kindFilter_ == 3 && !dynamic_cast<Game*>(item)) return false;
        if (availableOnly_ && item->countAvailable() == 0) return false;

        std::string term = toLower(trim(search_));
        if (term.empty()) return true;
        std::string idText = std::to_string(item->getId());
        std::string base = term.substr(0, term.find('-'));
        if (!base.empty() && ids::allDigits(base) && idText.rfind(base, 0) == 0) return true;
        return item->matchesSearch(term) || contains(toLower(item->display_item()), term);
    }

    // ----- actions -----
    Tone advanceDays(int days) {
        lib_.clock->increment(days);
        lib_.catalog->processExpiredHolds(today());   // missed pickups pass to the next in line
        std::cout << "Success! It is now Day " << today() << ".\n";
        return Tone::Auto;
    }

    Tone signIn(std::string email, std::string password) {
        email = trim(email);
        Tone result = Tone::Error;
        for (const Account& a : accounts_) {
            if (a.email != email) continue;
            bool ok = false;
            if (a.role == "patron") {
                Patron* p = lib_.getPatron(email);
                ok = p != nullptr && p->signIn(email, password);
                if (ok) patron_ = p;
            } else {
                ok = verifyPassword(a.hash, password);
                patron_ = nullptr;
            }
            if (ok) {
                signedIn_ = true;
                isLibrarian_ = a.role == "librarian";
                userName_ = a.name;
                userEmail_ = a.email;
                selectedId_ = 0;
                std::cout << "Signed in as " << a.name << " (" << a.role << ").\n";
                result = Tone::Ok;
            }
            break;
        }
        wipe(password);
        if (result != Tone::Ok) std::cout << "Incorrect email or password.\n";
        return result;
    }

    void signOut() {
        if (patron_) patron_->signOut();
        signedIn_ = false;
        isLibrarian_ = false;
        patron_ = nullptr;
        userName_.clear();
        userEmail_.clear();
        selectedId_ = 0;
        deskPatronEmail_.clear();
        setStatus("Signed out.", Tone::Info);
    }

    Tone createAccount(std::string name, std::string email, std::string password, std::string confirm, bool librarian) {
        name = trim(name);
        email = trim(email);
        auto fail = [&](const char* why) {
            wipe(password);
            wipe(confirm);
            std::cout << why << '\n';
            return Tone::Error;
        };
        if (name.empty() || email.empty()) return fail("Name and email are required.");
        if (email.find('@') == std::string::npos) return fail("Enter a valid email address.");
        if (name.find_first_of("\r\n") != std::string::npos || email.find_first_of(",\"\r\n ") != std::string::npos)
            return fail("Name or email contains characters that are not allowed.");
        for (const Account& a : accounts_) {
            if (a.email == email) return fail("This user already exists.");
        }
        if (password.size() < static_cast<std::size_t>(kMinPasswordLength))
            return fail("Password must be at least 8 characters.");
        if (password != confirm) return fail("Passwords do not match.");

        // Library::createAccount is a blocking console prompt, so register through
        // importUsers(): a one-row CSV holding the Argon2 hash (never the plain text).
        std::string hash = hashPassword(password);
        wipe(password);
        wipe(confirm);
        fs::path tmp = fs::temp_directory_path() / "library_gui_new_account.csv";
        try {
            csv::writeFile(tmp.string(), "name,email,password_hash,role",
                           {{name, email, hash, librarian ? "librarian" : "patron"}});
            lib_.importUsers(tmp.string());
        } catch (const std::exception& e) {
            std::cout << "Could not create account: " << e.what() << '\n';
        }
        std::error_code ec;
        fs::remove(tmp, ec);

        accounts_ = readAccounts(lib_.accountsPath);
        for (const Account& a : accounts_) {
            if (a.email != email) continue;
            signedIn_ = true;
            isLibrarian_ = librarian;
            userName_ = a.name;
            userEmail_ = a.email;
            patron_ = librarian ? nullptr : lib_.getPatron(email);
            selectedId_ = 0;
            std::cout << "Success! Account created for " << name << ".\n";
            return Tone::Ok;
        }
        std::cout << "Account could not be created.\n";
        return Tone::Error;
    }

    Tone importDemoUsers() {
        const std::string file = "data/users_demo.csv";
        if (!fs::exists(file)) {
            std::cout << "Could not find " << file << ".\n";
            return Tone::Error;
        }
        std::size_t before = readAccounts(lib_.accountsPath).size();
        lib_.importUsers(file);
        std::size_t after = readAccounts(lib_.accountsPath).size();
        std::cout << "Success! Imported " << (after - before) << " demo account(s).\n";
        return Tone::Auto;
    }

    Tone checkout(const std::string& patronEmail, const std::string& itemText) {
        Patron* p = lib_.getPatron(patronEmail);
        if (p == nullptr) {
            std::cout << "Choose a patron first.\n";
            return Tone::Error;
        }
        auto parsed = ids::parseAnyId(trim(itemText));
        if (!parsed || !lib_.catalog->isValidItemId(parsed->base)) {
            std::cout << "Item ID not found.\n";
            return Tone::Error;
        }
        lib_.catalog->checkout(p, parsed->base, today());
        return Tone::Auto;
    }

    Tone returnCopy(const std::string& copyId) {
        lib_.catalog->returnCopy(patron_, copyId, today());
        return Tone::Auto;
    }

    Tone reportLost(const std::string& copyId) {
        if (patron_ == nullptr || !patron_->hasBorrowed(copyId)) {
            std::cout << "Error: Item ID not found\n";
            return Tone::Error;
        }
        lib_.catalog->removeCopy(copyId, today(), true);
        saveCatalog();
        patron_->addLateFee(static_cast<int>(kLostItemFine / Patron::LATE_FEE_PER_DAY));
        std::cout << "Success! " << copyId << " reported lost. A $" << kLostItemFine
                  << " fine has been posted to your account.\n";
        return Tone::Auto;
    }

    Tone cancelHold(int itemId) {
        Item* item = lib_.catalog->getItem(itemId);
        if (patron_ == nullptr || item == nullptr || !item->checkHold(patron_)) {
            std::cout << "Error: Item ID not found.\n";
            return Tone::Error;
        }
        item->removeHold(patron_);
        item->refreshEligibility(today());
        patron_->removeHold(itemId);
        std::cout << "Success! Hold removed for " << item->getTitle() << ".\n";
        return Tone::Ok;
    }

    Tone payFees(double amount) {
        if (patron_ == nullptr) return Tone::Error;
        if (!(amount > 0.0)) {
            std::cout << "Enter an amount greater than $0.00.\n";
            return Tone::Error;
        }
        if (patron_->getAccountDebt() <= 0.0) {
            std::cout << "This account does not have any fees.\n";
            return Tone::Info;
        }
        double paid = patron_->payAccountDebt(amount);
        char buf[160];
        std::snprintf(buf, sizeof buf, "Success! Paid $%.2f. Change returned: $%.2f. Remaining balance: $%.2f.",
                      paid, amount - paid, patron_->getAccountDebt());
        std::cout << buf << '\n';
        return Tone::Ok;
    }

    Tone addCopy(int itemId) {
        int copyNum = lib_.catalog->addCopy(itemId, today());
        if (copyNum == 0) {
            std::cout << "No such item.\n";
            return Tone::Error;
        }
        std::cout << "Success! Added copy " << ids::formatCopyId(itemId, copyNum) << ".\n";
        saveCatalog();
        return Tone::Auto;
    }

    Tone removeCopy(const std::string& copyId, bool force) {
        using R = Catalog::RemoveResult;
        R result = lib_.catalog->removeCopy(copyId, today(), force);
        switch (result) {
            case R::NeedsConfirm:
                confirm_.kind = Confirm::Kind::RemoveLastCopy;
                confirm_.copyId = copyId;
                confirm_.message = copyId + " is the last copy, but patrons are waiting for it.\n"
                                            "Remove it anyway? Their holds will be cancelled.";
                confirm_.requestOpen = true;
                std::cout << copyId << " is the last copy and has a waitlist; confirm to remove it.\n";
                return Tone::Info;
            case R::CheckedOut:
                std::cout << "Error: " << copyId << " is checked out and cannot be removed.\n";
                return Tone::Error;
            case R::Removed:
                std::cout << "Success! Removed " << copyId << ".\n";
                saveCatalog();
                return Tone::Auto;
            case R::TitleRemoved:
                std::cout << "Success! Removed " << copyId << ". That was the last copy, so the title was removed.\n";
                saveCatalog();
                return Tone::Auto;
            default:
                std::cout << "Error: " << copyId << " does not exist.\n";
                return Tone::Error;
        }
    }

    Tone addItem(NewItemForm f) {
        f.title = trim(f.title);
        if (f.title.empty()) {
            std::cout << "Error: a title is required.\n";
            return Tone::Error;
        }
        for (const std::string* s : {&f.title, &f.author, &f.isbn, &f.format, &f.genre, &f.series,
                                     &f.narrator, &f.developer, &f.rating}) {
            if (unsafeForCatalogCsv(*s)) {
                std::cout << "Error: commas and quotes are not allowed (use ';' to separate genres).\n";
                return Tone::Error;
            }
        }
        if (f.pages < 0 || f.volume < 0 || f.minutes < 0 || f.year < 0) {
            std::cout << "Error: numbers cannot be negative.\n";
            return Tone::Error;
        }

        Item* item = nullptr;   // "" ID: the catalog assigns the next free one
        if (f.kind == 0) {
            item = new Book("", f.isbn, f.title, f.author, f.format, f.genre, f.series, f.volume, f.pages);
        } else if (f.kind == 1) {
            item = new Audiobook("", f.title, f.author, f.narrator, f.genre, f.series, f.volume, f.minutes);
        } else {
            item = new Game("", f.title, f.developer, platformName(f.platform + 1), f.rating, f.genre, f.year);
        }

        int id = lib_.catalog->addItemToCatalog(item);   // takes ownership
        if (id == 0) {
            std::cout << "Error: no IDs left for this item type.\n";
            return Tone::Error;
        }
        Item* added = lib_.catalog->getItem(id);
        added->refreshEligibility(today());   // matters if it became an extra copy of an existing game
        std::cout << "Success! Added " << f.title << " as "
                  << ids::formatCopyId(id, added->getCopies().back().copyNum) << ".\n";
        saveCatalog();
        selectedId_ = id;
        return Tone::Auto;
    }

    // ----- drawing: shell -----
    void drawHeader() {
        ImGuiStyle& style = ImGui::GetStyle();
        ImGui::PushFont(nullptr, style.FontSizeBase * 1.35f);
        ImGui::TextUnformatted("Library Circulation");
        ImGui::PopFont();

        ImGui::SameLine(0, 24);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kColorInfo, "Day %d", today());

        ImGui::SameLine(0, 24);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
        ImGui::InputInt("##advance", &advanceBy_);
        advanceBy_ = std::clamp(advanceBy_, 1, kMaxAdvanceDays);
        ImGui::SameLine();
        if (ImGui::Button(advanceBy_ == 1 ? "Advance 1 day" : "Advance days")) {
            int days = advanceBy_;
            queue([this, days] { return advanceDays(days); });
        }

        if (signedIn_) {
            std::string who = userName_ + (isLibrarian_ ? "  (librarian)" : "  (patron)");
            float w = ImGui::CalcTextSize(who.c_str()).x + ImGui::CalcTextSize("Sign out").x +
                      style.FramePadding.x * 2 + style.ItemSpacing.x;
            ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - w - style.WindowPadding.x));
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(who.c_str());
            ImGui::SameLine();
            if (ImGui::Button("Sign out")) signOut();
        }
    }

    void drawStatus() {
        if (status_.empty()) return;
        ImGui::PushStyleColor(ImGuiCol_Text, colorFor(tone_));
        ImGui::TextWrapped("%s", status_.c_str());
        ImGui::PopStyleColor();
    }

    void drawLog() {
        ImGui::Checkbox("Activity log", &showLog_);
        if (!showLog_) return;
        if (ImGui::BeginChild("##log", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
            for (const std::string& l : log_.lines()) ImGui::TextDisabled("%s", l.c_str());
            if (seenLogVersion_ != log_.version()) {
                ImGui::SetScrollHereY(1.0f);
                seenLogVersion_ = log_.version();
            }
        }
        ImGui::EndChild();
    }

    void drawConfirmModal() {
        if (confirm_.requestOpen) {
            ImGui::OpenPopup("Please confirm");
            confirm_.requestOpen = false;
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (!ImGui::BeginPopupModal("Please confirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28);
        ImGui::TextUnformatted(confirm_.message.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();

        if (ImGui::Button("Confirm")) {
            std::string copyId = confirm_.copyId;
            if (confirm_.kind == Confirm::Kind::RemoveLastCopy) {
                queue([this, copyId] { return removeCopy(copyId, true); });
            } else if (confirm_.kind == Confirm::Kind::ReportLost) {
                queue([this, copyId] { return reportLost(copyId); });
            }
            confirm_.kind = Confirm::Kind::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            confirm_.kind = Confirm::Kind::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // ----- drawing: sign in / create account -----
    void drawLogin() {
        const float width = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 26);
        ImGui::SetCursorPos(ImVec2((ImGui::GetContentRegionAvail().x - width) * 0.5f,
                                   ImGui::GetCursorPosY() + ImGui::GetFontSize() * 2));
        if (ImGui::BeginChild("##login", ImVec2(width, 0), ImGuiChildFlags_AutoResizeY)) {
            drawLoginForms();
        }
        ImGui::EndChild();
    }

    void drawLoginForms() {
        if (ImGui::BeginTabBar("##auth")) {
            if (ImGui::BeginTabItem("Sign in")) {
                ImGui::Spacing();
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##email", "Email", &loginEmail_);
                ImGui::SetNextItemWidth(-1);
                bool enter = ImGui::InputTextWithHint("##password", "Password", &loginPassword_,
                                                      ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
                ImGui::Spacing();
                if (ImGui::Button("Sign in", ImVec2(-1, 0)) || enter) {
                    std::string email = loginEmail_, password = loginPassword_;
                    wipe(loginPassword_);
                    queue([this, email, password] { return signIn(email, password); });
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Create account")) {
                ImGui::Spacing();
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##name", "Full name", &newName_);
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##newemail", "Email", &newEmail_);
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##newpw", "Password (8+ characters)", &newPassword_, ImGuiInputTextFlags_Password);
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##newpw2", "Confirm password", &newConfirm_, ImGuiInputTextFlags_Password);
                ImGui::RadioButton("Patron", &newRole_, 0);
                ImGui::SameLine();
                ImGui::RadioButton("Librarian", &newRole_, 1);
                ImGui::Spacing();
                if (ImGui::Button("Create account", ImVec2(-1, 0))) {
                    std::string n = newName_, e = newEmail_, p = newPassword_, c = newConfirm_;
                    bool librarian = newRole_ == 1;
                    wipe(newPassword_);
                    wipe(newConfirm_);
                    queue([this, n, e, p, c, librarian] { return createAccount(n, e, p, c, librarian); });
                }
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextDisabled("%zu account(s), %zu title(s) loaded", accounts_.size(), items_.size());
        if (ImGui::Button("Import demo users")) queue([this] { return importDemoUsers(); });
        ImGui::SameLine();
        ImGui::TextDisabled("(logins are in data/users_demo.csv)");
    }

    // ----- drawing: catalog (shared) -----
    void drawCatalog(bool librarian) {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18);
        ImGui::InputTextWithHint("##search", "Search title, author or ID", &search_);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9);
        ImGui::Combo("##kind", &kindFilter_, "All types\0Books\0Audiobooks\0Games\0");
        ImGui::SameLine();
        ImGui::Checkbox("Available now", &availableOnly_);

        const float detailWidth = ImGui::GetContentRegionAvail().x * 0.40f;
        if (ImGui::BeginChild("##list", ImVec2(-detailWidth - ImGui::GetStyle().ItemSpacing.x, 0))) {
            drawCatalogTable(librarian);
        }
        ImGui::EndChild();
        ImGui::SameLine();
        if (ImGui::BeginChild("##detail", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
            drawItemDetail(librarian);
        }
        ImGui::EndChild();
    }

    void drawCatalogTable(bool librarian) {
        const int columns = librarian ? 4 : 5;
        ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp;
        if (!ImGui::BeginTable("##items", columns, flags)) return;
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Availability", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        if (!librarian) ImGui::TableSetupColumn("You", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();

        int shown = 0;
        for (Item* item : items_) {
            if (!matchesFilters(item)) continue;
            ++shown;
            ImGui::TableNextRow();
            ImGui::PushID(item->getId());
            ImGui::TableNextColumn();
            if (ImGui::Selectable(std::to_string(item->getId()).c_str(), selectedId_ == item->getId(),
                                  ImGuiSelectableFlags_SpanAllColumns)) {
                selectedId_ = item->getId();
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(typeLabel(item).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(item->getTitle().c_str());
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, item->countAvailable() > 0 ? kColorOk : kColorWarn);
            ImGui::TextUnformatted(item->availabilityText(today()).c_str());
            ImGui::PopStyleColor();
            if (!librarian) {
                ImGui::TableNextColumn();
                std::string s = statusFor(item, patron_);
                if (s == "Borrowed" || s == "On Hold") ImGui::TextColored(kColorInfo, "%s", s.c_str());
                else ImGui::TextDisabled("-");
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
        if (shown == 0) ImGui::TextDisabled("No matching items.");
    }

    void drawItemDetail(bool librarian) {
        Item* item = selectedId_ ? lib_.catalog->getItem(selectedId_) : nullptr;
        if (item == nullptr) {
            ImGui::TextDisabled("Select an item to see its details.");
            return;
        }
        const int id = item->getId();

        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
        ImGui::TextWrapped("%s", item->getTitle().c_str());
        ImGui::PopFont();
        ImGui::TextDisabled("%s  |  ID %d", typeLabel(item).c_str(), id);
        ImGui::Spacing();
        ImGui::TextWrapped("%s", item->display_item().c_str());
        ImGui::Spacing();
        ImGui::TextColored(item->countAvailable() > 0 ? kColorOk : kColorWarn, "%s",
                           item->availabilityText(today()).c_str());

        ImGui::SeparatorText("Copies");
        if (ImGui::BeginTable("##copies", librarian ? 4 : 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Copy");
            ImGui::TableSetupColumn("Status");
            ImGui::TableSetupColumn("Due");
            if (librarian) ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableHeadersRow();
            for (const Copy& c : item->getCopies()) {
                std::string copyId = ids::formatCopyId(id, c.copyNum);
                ImGui::PushID(c.copyNum);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(copyId.c_str());
                ImGui::TableNextColumn();
                if (c.status == CopyStatus::AVAILABLE) {
                    ImGui::TextColored(kColorOk, "Available");
                } else if (librarian && c.borrower != nullptr) {
                    ImGui::TextColored(kColorWarn, "Out - %s", c.borrower->getUserName().c_str());
                } else if (patron_ != nullptr && c.borrower == patron_) {
                    ImGui::TextColored(kColorInfo, "Borrowed by you");
                } else {
                    ImGui::TextColored(kColorWarn, "Checked out");
                }
                ImGui::TableNextColumn();
                if (c.status == CopyStatus::CHECKED_OUT) {
                    if (today() > c.dueDay) ImGui::TextColored(kColorError, "Day %d (late)", c.dueDay);
                    else ImGui::Text("Day %d", c.dueDay);
                } else {
                    ImGui::TextDisabled("-");
                }
                if (librarian) {
                    ImGui::TableNextColumn();
                    ImGui::BeginDisabled(c.status == CopyStatus::CHECKED_OUT);
                    if (ImGui::SmallButton("Remove")) queue([this, copyId] { return removeCopy(copyId, false); });
                    ImGui::EndDisabled();
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        if (librarian) {
            if (ImGui::Button("Add a copy")) queue([this, id] { return addCopy(id); });

            ImGui::SeparatorText("Hold queue");
            std::vector<std::pair<int, Patron*>> queueList;
            for (Patron* p : patrons()) {
                int pos = item->queuePosition(p);
                if (pos >= 0) queueList.emplace_back(pos, p);
            }
            std::sort(queueList.begin(), queueList.end());
            if (queueList.empty()) ImGui::TextDisabled("Nobody is waiting.");
            for (const auto& [pos, p] : queueList) {
                if (item->isEligible(p)) {
                    ImGui::TextColored(kColorOk, "#%d  %s - ready, pick up by day %d", pos + 1, p->getUserName().c_str(),
                                       item->pickupDeadlineFor(p));
                } else {
                    ImGui::Text("#%d  %s", pos + 1, p->getUserName().c_str());
                }
            }

            ImGui::SeparatorText("Check out for a patron");
            drawPatronCombo("##detailpatron");
            ImGui::SameLine();
            ImGui::BeginDisabled(deskPatronEmail_.empty());
            if (ImGui::Button("Check out / place hold")) {
                std::string email = deskPatronEmail_, idText = std::to_string(id);
                queue([this, email, idText] { return checkout(email, idText); });
            }
            ImGui::EndDisabled();
        } else {
            ImGui::SeparatorText("Your status");
            if (item->patronHasCopy(patron_)) {
                ImGui::TextColored(kColorInfo, "You have a copy of this item (see My loans).");
            } else if (item->checkHold(patron_)) {
                int pos = item->queuePosition(patron_);
                if (item->isEligible(patron_)) {
                    ImGui::TextColored(kColorOk, "Ready for you - pick up by day %d.", item->pickupDeadlineFor(patron_));
                } else {
                    int wait = item->estimateWait(pos, today());
                    if (wait >= 0) ImGui::Text("On hold: #%d in line, about %d day(s).", pos + 1, wait);
                    else ImGui::Text("On hold: #%d in line.", pos + 1);
                }
            } else {
                ImGui::TextDisabled("Ask a librarian to check this out or place a hold for you.");
            }
        }
    }

    void drawPatronCombo(const char* id) {
        std::string preview = "Choose patron...";
        std::vector<Patron*> list = patrons();
        for (Patron* p : list) {
            if (p->getEmail() == deskPatronEmail_) preview = p->getUserName() + " <" + p->getEmail() + ">";
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16);
        if (ImGui::BeginCombo(id, preview.c_str())) {
            if (list.empty()) ImGui::TextDisabled("No patron accounts yet.");
            for (Patron* p : list) {
                std::string label = p->getUserName() + " <" + p->getEmail() + ">";
                bool selected = p->getEmail() == deskPatronEmail_;
                if (ImGui::Selectable(label.c_str(), selected)) deskPatronEmail_ = p->getEmail();
                if (selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
    }

    // ----- drawing: patron -----
    void drawPatron() {
        if (patron_ == nullptr) return;
        std::vector<Loan> loans = loansOf(patron_);
        std::vector<Hold> holds = holdsOf(patron_);
        int ready = static_cast<int>(std::count_if(holds.begin(), holds.end(), [](const Hold& h) { return h.ready; }));

        char loansLabel[64], holdsLabel[64], feesLabel[64];
        std::snprintf(loansLabel, sizeof loansLabel, "My loans (%zu)###loans", loans.size());
        if (ready > 0) std::snprintf(holdsLabel, sizeof holdsLabel, "My holds (%zu, %d ready)###holds", holds.size(), ready);
        else std::snprintf(holdsLabel, sizeof holdsLabel, "My holds (%zu)###holds", holds.size());
        std::snprintf(feesLabel, sizeof feesLabel, "Fees ($%.2f)###fees", patron_->getAccountDebt());

        if (!ImGui::BeginTabBar("##patron")) return;
        if (ImGui::BeginTabItem("Catalog")) {
            drawCatalog(false);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(loansLabel)) {
            drawLoans(loans);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(holdsLabel)) {
            drawHolds(holds);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(feesLabel)) {
            drawFees();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    void drawLoans(const std::vector<Loan>& loans) {
        if (loans.empty()) {
            ImGui::TextDisabled("You have nothing checked out.");
            return;
        }
        if (!ImGui::BeginTable("##loans", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                                                ImGuiTableFlags_SizingStretchProp)) {
            return;
        }
        ImGui::TableSetupColumn("Copy", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Due", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch, 1.5f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (const Loan& l : loans) {
            ImGui::PushID(l.copyId.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(l.copyId.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(l.title.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("Day %d", l.dueDay);
            ImGui::TableNextColumn();
            int left = l.dueDay - today();
            if (left < 0) {
                ImGui::TextColored(kColorError, "Overdue %d day(s): $%.2f fee on return", -left,
                                   -left * Patron::LATE_FEE_PER_DAY);
            } else if (left == 0) {
                ImGui::TextColored(kColorWarn, "Due today");
            } else if (left <= 2) {
                ImGui::TextColored(kColorWarn, "Due in %d day(s)", left);
            } else {
                ImGui::Text("Due in %d days", left);
            }
            ImGui::TableNextColumn();
            std::string copyId = l.copyId;
            if (ImGui::SmallButton("Return")) queue([this, copyId] { return returnCopy(copyId); });
            ImGui::SameLine();
            if (ImGui::SmallButton("Report lost")) {
                confirm_.kind = Confirm::Kind::ReportLost;
                confirm_.copyId = copyId;
                confirm_.message = "Report " + copyId + " (" + l.title + ") as lost?\nA $" +
                                   std::to_string(kLostItemFine) + " fine will be added to your account.";
                confirm_.requestOpen = true;
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    void drawHolds(const std::vector<Hold>& holds) {
        if (holds.empty()) {
            ImGui::TextDisabled("You have no holds.");
            return;
        }
        if (!ImGui::BeginTable("##holds", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                                                ImGuiTableFlags_SizingStretchProp)) {
            return;
        }
        ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (const Hold& h : holds) {
            ImGui::PushID(h.itemId);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%d", h.itemId);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(h.title.c_str());
            ImGui::TableNextColumn();
            if (h.ready) {
                ImGui::TextColored(kColorOk, "Ready - pick up by day %d", h.pickupBy);
            } else if (h.waitDays >= 0) {
                ImGui::Text("#%d in line, about %d day(s)", h.position + 1, h.waitDays);
            } else {
                ImGui::Text("#%d in line", h.position + 1);
            }
            ImGui::TableNextColumn();
            int itemId = h.itemId;
            if (ImGui::SmallButton("Cancel hold")) queue([this, itemId] { return cancelHold(itemId); });
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    void drawFees() {
        double debt = patron_->getAccountDebt();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.3f);
        ImGui::TextColored(debt > 0 ? kColorWarn : kColorOk, "Balance: $%.2f", debt);
        ImGui::PopFont();
        ImGui::TextDisabled("Late returns cost $%.2f per day; lost items cost $%d.", Patron::LATE_FEE_PER_DAY, kLostItemFine);
        ImGui::Spacing();
        ImGui::BeginDisabled(debt <= 0.0);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9);
        ImGui::InputDouble("Amount ($)", &payAmount_, 1.0, 10.0, "%.2f");
        payAmount_ = std::max(0.0, payAmount_);
        ImGui::SameLine();
        if (ImGui::Button("Pay full balance")) payAmount_ = debt;
        ImGui::SameLine();
        if (ImGui::Button("Pay")) {
            double amount = payAmount_;
            payAmount_ = 0.0;
            queue([this, amount] { return payFees(amount); });
        }
        ImGui::EndDisabled();
    }

    // ----- drawing: librarian -----
    void drawLibrarian() {
        char catalogLabel[64];
        std::snprintf(catalogLabel, sizeof catalogLabel, "Catalog (%zu titles)###catalog", items_.size());
        if (!ImGui::BeginTabBar("##librarian")) return;
        if (ImGui::BeginTabItem(catalogLabel)) {
            drawCatalog(true);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Circulation desk")) {
            drawDesk();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Add item")) {
            drawAddItem();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Patrons")) {
            drawPatronsTable();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    void drawDesk() {
        ImGui::TextDisabled("Check out an item for a patron. If no copy is free, the patron joins the hold queue.");
        ImGui::Spacing();
        drawPatronCombo("##deskpatron");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9);
        bool enter = ImGui::InputTextWithHint("##deskitem", "Item ID, e.g. 10001", &deskItemId_,
                                              ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        bool ready = !deskPatronEmail_.empty() && !trim(deskItemId_).empty();
        ImGui::BeginDisabled(!ready);
        bool clicked = ImGui::Button("Check out / place hold");
        ImGui::EndDisabled();
        if (ready && (clicked || enter)) {
            std::string email = deskPatronEmail_, idText = deskItemId_;
            queue([this, email, idText] { return checkout(email, idText); });
        }

        Patron* p = lib_.getPatron(deskPatronEmail_);
        if (p == nullptr) return;

        ImGui::SeparatorText((p->getUserName() + " <" + p->getEmail() + ">").c_str());
        double debt = p->getAccountDebt();
        ImGui::TextColored(debt > 0 ? kColorWarn : kColorOk, "Balance: $%.2f", debt);

        std::vector<Loan> loans = loansOf(p);
        ImGui::Text("Loans (%zu)", loans.size());
        for (const Loan& l : loans) {
            int left = l.dueDay - today();
            ImGui::BulletText("%s  %s  - due day %d", l.copyId.c_str(), l.title.c_str(), l.dueDay);
            if (left < 0) {
                ImGui::SameLine();
                ImGui::TextColored(kColorError, "(%d day(s) late)", -left);
            }
        }
        std::vector<Hold> holds = holdsOf(p);
        ImGui::Text("Holds (%zu)", holds.size());
        for (const Hold& h : holds) {
            if (h.ready) ImGui::BulletText("%d  %s  - ready, pick up by day %d", h.itemId, h.title.c_str(), h.pickupBy);
            else ImGui::BulletText("%d  %s  - #%d in line", h.itemId, h.title.c_str(), h.position + 1);
        }
    }

    void drawAddItem() {
        ImGui::RadioButton("Book", &form_.kind, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Audiobook", &form_.kind, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Game", &form_.kind, 2);
        ImGui::Spacing();

        const float w = ImGui::GetFontSize() * 22;
        auto text = [w](const char* label, std::string* value, const char* hint = "") {
            ImGui::SetNextItemWidth(w);
            ImGui::InputTextWithHint(label, hint, value);
        };
        auto number = [w](const char* label, int* value) {
            ImGui::SetNextItemWidth(w * 0.5f);
            ImGui::InputInt(label, value);
            *value = std::max(0, *value);
        };

        text("Title", &form_.title);
        if (form_.kind == 0) {
            text("Author", &form_.author);
            text("ISBN", &form_.isbn, "978-...");
            text("Format", &form_.format, "Novel, Manga, ...");
            text("Genre", &form_.genre, "separate with ;");
            text("Series", &form_.series);
            number("Volume", &form_.volume);
            number("Pages", &form_.pages);
        } else if (form_.kind == 1) {
            text("Author", &form_.author);
            text("Narrator", &form_.narrator);
            text("Genre", &form_.genre, "separate with ;");
            text("Series", &form_.series);
            number("Volume", &form_.volume);
            number("Length (minutes)", &form_.minutes);
        } else {
            text("Developer", &form_.developer);
            ImGui::SetNextItemWidth(w);
            ImGui::Combo("Platform", &form_.platform, "PC\0PS4\0PS5\0Xbox One\0Xbox Series\0Switch\0Switch 2\0Other\0");
            text("Rating", &form_.rating, "E, T, M, ...");
            text("Genre", &form_.genre, "separate with ;");
            number("Release year", &form_.year);
        }
        ImGui::Spacing();
        ImGui::BeginDisabled(trim(form_.title).empty());
        if (ImGui::Button("Add to catalog")) {
            NewItemForm f = form_;
            queue([this, f] { return addItem(f); });
            form_ = NewItemForm{};
            form_.kind = f.kind;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled("Adding an existing game on the same platform adds another copy.");
    }

    void drawPatronsTable() {
        std::vector<Patron*> list = patrons();
        if (list.empty()) {
            ImGui::TextDisabled("No patron accounts yet.");
            return;
        }
        ImGui::TextDisabled("Click a patron to select them at the circulation desk.");
        if (!ImGui::BeginTable("##patrons", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                                                   ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY)) {
            return;
        }
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name");
        ImGui::TableSetupColumn("Email");
        ImGui::TableSetupColumn("Balance", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Loans", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Holds", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (Patron* p : list) {
            ImGui::PushID(p->getEmail().c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable(p->getUserName().c_str(), deskPatronEmail_ == p->getEmail(),
                                  ImGuiSelectableFlags_SpanAllColumns)) {
                deskPatronEmail_ = p->getEmail();
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(p->getEmail().c_str());
            ImGui::TableNextColumn();
            double debt = p->getAccountDebt();
            if (debt > 0) ImGui::TextColored(kColorWarn, "$%.2f", debt);
            else ImGui::TextDisabled("$0.00");
            ImGui::TableNextColumn();
            ImGui::Text("%zu", loansOf(p).size());
            ImGui::TableNextColumn();
            ImGui::Text("%zu", holdsOf(p).size());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
};

// ---------------------------------------------------------------------------
// Startup helpers
// ---------------------------------------------------------------------------

/** The core uses paths relative to the project root (data/...). */
bool enterProjectRoot(const std::string& explicitRoot) {
    std::error_code ec;
    std::vector<fs::path> candidates;
    if (!explicitRoot.empty()) candidates.emplace_back(explicitRoot);
    candidates.push_back(fs::current_path(ec));
    candidates.emplace_back(LIBRARY_PROJECT_ROOT);
    for (const fs::path& candidate : candidates) {
        if (!candidate.empty() && fs::exists(candidate / "data" / "Items", ec)) {
            fs::current_path(candidate, ec);
            return !ec;
        }
    }
    return false;
}

void loadFont(float size) {
    ImGuiIO& io = ImGui::GetIO();
    const char* candidates[] = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",    // macOS
        "/Library/Fonts/Arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf",                    // Windows
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", // Debian/Ubuntu
        "/usr/share/fonts/TTF/DejaVuSans.ttf",             // Arch
    };
    std::error_code ec;
    for (const char* path : candidates) {
        if (fs::exists(path, ec) && io.Fonts->AddFontFromFileTTF(path, size) != nullptr) return;
    }
    io.Fonts->AddFontDefault();
}

void applyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 5.0f;
    style.FramePadding = ImVec2(8, 5);
    style.ItemSpacing = ImVec2(8, 7);
    style.WindowPadding = ImVec2(14, 12);
    style.CellPadding = ImVec2(6, 4);
    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.11f, 0.13f, 1.0f);
    c[ImGuiCol_ChildBg] = ImVec4(0.12f, 0.13f, 0.16f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.22f, 0.36f, 0.58f, 0.55f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.42f, 0.68f, 0.75f);
    c[ImGuiCol_Button] = ImVec4(0.22f, 0.36f, 0.58f, 0.70f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.45f, 0.72f, 1.0f);
    c[ImGuiCol_Tab] = ImVec4(0.16f, 0.20f, 0.28f, 1.0f);
    c[ImGuiCol_TabSelected] = ImVec4(0.24f, 0.38f, 0.60f, 1.0f);
}

void glfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", error, description);
}

/** Puts std::cout / std::cerr back before the capture buffer is destroyed */
struct StreamRedirect {
    std::streambuf* out;
    std::streambuf* err;
    explicit StreamRedirect(std::streambuf* to) : out(std::cout.rdbuf(to)), err(std::cerr.rdbuf(to)) {}
    ~StreamRedirect() {
        std::cout.rdbuf(out);
        std::cerr.rdbuf(err);
    }
    StreamRedirect(const StreamRedirect&) = delete;
    StreamRedirect& operator=(const StreamRedirect&) = delete;
};

} // namespace

int main(int argc, char* argv[]) {
    std::string importFile;
    std::string root;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-u") {
            importFile = "data/users_demo.csv";
            if (i + 1 < argc && argv[i + 1][0] != '-') importFile = argv[++i];
        } else if (arg == "--root" && i + 1 < argc) {
            root = argv[++i];
        }
    }

    if (sodium_init() < 0) {
        std::fprintf(stderr, "Failed to initialize libsodium\n");
        return 1;
    }
    if (!enterProjectRoot(root)) {
        std::fprintf(stderr, "Could not find the project's data/Items folder. Run from the project root or pass --root <dir>.\n");
        return 1;
    }

    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) return 1;

#if defined(__APPLE__)
    const char* glslVersion = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    const char* glslVersion = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    float scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    GLFWwindow* window = glfwCreateWindow(static_cast<int>(1280 * scale), static_cast<int>(820 * scale),
                                          "Library Circulation", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;   // don't write imgui.ini into the project
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    applyTheme();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
    loadFont(17.0f);
    style.FontSizeBase = 17.0f;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    {
        LogBuffer logBuffer(std::cout.rdbuf());
        StreamRedirect redirect(&logBuffer);

        GuiApp app(logBuffer);
        app.load(importFile);

        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
                glfwWaitEventsTimeout(0.1);
                continue;
            }

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            app.frame();

            ImGui::Render();
            int w = 0, h = 0;
            glfwGetFramebufferSize(window, &w, &h);
            glViewport(0, 0, w, h);
            glClearColor(0.10f, 0.11f, 0.13f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(window);
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
