#include <iostream>
#include <string>
#include <Library.h>

using namespace std;

enum State {
    MENU, EXIT
};

int main(int argc, char* argv[]) {
    if (sodium_init() < 0) {
        std::cerr << "Failed to initialize libsodium" << std::endl;
        return 1;
    }

    Library* library = new Library();
    
    library->loadAccounts();                       // data/Accounts.csv, if it exists

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "-u") {
            std::string filename = "data/users_demo.csv";

            if (i + 1 < argc && argv[i + 1][0] != '-') {
                filename = argv[++i];
            }

            std::cout << "Importing users from " << filename << '\n';
            library->importUsers(filename);        // was: preloadUsers(filename)
        }
    }

    State state = MENU;
    string choice;
    while(state != EXIT){
        // cout << "=================================" << endl;
        cout << endl;
        cout << "Welcome to the library main page!" << endl;
        cout << "============== MENU ==============" << endl;
        cout << "1) Sign In" << endl;
        cout << "2) Create Patron Account" << endl;
        cout << "3) Create Librarian Account" << endl;
        cout << "4) Increment Day" << endl;
        cout << "5) EXIT" << endl;
        cout << "==================================" << endl;
        cout << "Enter an integer: ";
        getline(cin >> std::ws, choice);
        cout << endl;

        if (choice == "1"){
            library->signin();
        } else if (choice == "2"){
            library->createAccount(false);
        } else if (choice == "3"){
            library->createAccount(true);
        }else if (choice == "4"){
            library->incrementClock();
        } else if (choice == "5"){
            state = EXIT;
        } 
        
        
    
    }

    return 0;
}