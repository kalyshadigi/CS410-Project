# **Project 7: Library Circulation and Hold Management System**

By: Kalysha Melendez Hernandez, Harman Kaur, Wren Root, Leonardo Navarro Mercado

## **Project Goal Statement**

Develop a library circulation system that manages materials, patrons, checkouts, returns, and requests for unavailable items.

## **How to Build and Run**

### Prerequisites:

Before building the project install:
- Git
- CMake (3.24 or newer)
- A C++ 17-compatible compiler
- vckpg and libsodium (shown below)

### 1. Install vcpkg and libsodium **if you don't have it already** 
(Windows):
In powershell, run these commands:
```powershell
cd C:\
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat -disableMetrics
.\vcpkg integrate install
.\vcpkg install libsodium:x64-windows
```

### 2. Configure the project:

Windows:
```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
```
Linux:
```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake 
```
macOS (Apple Silicon):
```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake 
```

CMake will automatically download and install the dependencies specified in vcpkg.json

### 3. Build:
```bash
     cmake --build build 
```

### 4. Run the application
```bash
    ./build/Debug/app
```

### Optional Demo

   > 1. use demo mode (`-u` flag to preload users)
   > 2. create librarian account [admin, Wren, “password”] **\<invisible typing\>**
   > 3. search for pre-loaded book (moby dick) & remember id 10001 **\<case insensitivity for searches\>**
   > 4. checkout for patron: [henry@lib.com, 10001 (Moby Dick)]
   > 5. create book: [Toby Rick] → remember id (10013?)
   > 6. checkout for patron: [emma@lib.com, (10013?)] → success!
   > 7. checkout for patron: [henry@lib.com, (10013?)] → unavailable, goes to holds automatically!
   > 8. sign out & sign in [henry@lib.com, henry]
   > 9. show borrowed books [should say Moby Dick]
   > 10. show books on hold [should say Toby Rick]
   > 11. sign out & sign in [emma@lib.com, emma]
   > 12. return item: [10013-1]
   > 13. sign out & sign in as librarian [alice@lib.com, alice]
   > 14. checkout for patron: [frank@lib.com, (10013?)]  → on hold for henry, so shouldn’t work
   > 15. checkout for patron [henry@lib.com , 10013] → successful!
   > 16. add copy of [10013]
   > 17. checkout for frank should now work
   > 18. exit system & reload
   > 19. sign in as [admin, password] & search for “oby’ → show both Moby Dick & Toby Rick
   > 20. if time: increment day, return book, show fines
   > 21. if time: report item as lost, show +75 in fines, show how item is removed from all holds, unless more copies exist.


### 5. Run tests:
```bash
ctest --test-dir build -C Debug --output-on-failure
```

### 6. Run GUI:
Switch to GUI branch for more information.

## Loading Users from a CSV File

Users can be preloaded from a CSV file using the `-u` flag. Since account information is preserved across sessions, this flag only has to be run once to load the sample users in. 

Use the default demo file:

```bash
./build/Debug/app -u
```

This loads:

```text
data/users_demo.csv
```

Use a custom CSV file instead:

```bash
./build/Debug/app -u my_users.csv
```

Each row in the CSV should contain the following fields:

```text
name, email, password, role
```

The first row is treated as a header and ignored.

Valid roles are:

- `patron`
- `librarian`

## **How to View Milestone 3**

Milestone 3 is a working vertical slice of our project. We chose to implement the account creation/signin for our library system.

Revert to Commit: 5eac56a

In this commit, we set up a menu system for our app and account creation, which is pretty straightforwards. You can create either a librarian or a patron account, which will automatically sign you in upon creation. Then, you can see your account dashboard and the choices of actions we will implement in the future. For example, a librarian account will show "2) Add to Catalog", which will enable the librarian to add an item into the catalog. In the same session, you can sign out of your account and sign back in. The system will notify you if your email is already in use, or if your password is incorrect. Accounts are not yet saved inbetween application runs.

build:
```bash
cmake -S . -B build
cmake --build build
```

run:
```bash
./build/Debug/app
```