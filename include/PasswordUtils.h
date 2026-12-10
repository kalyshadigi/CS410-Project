#pragma once
#include <iostream>
#include <string>
#include <stdexcept>
#include <sodium.h>

#ifdef _WIN32
  #include <windows.h>
#else
  #include <termios.h>
  #include <unistd.h>
#endif

// Reads a line from stdin without echoing it.
inline std::string readPassword(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string pw;

#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(h, &mode);
    SetConsoleMode(h, mode & ~ENABLE_ECHO_INPUT);
    std::getline(std::cin, pw);
    SetConsoleMode(h, mode);
#else
    termios oldTerm{};
    bool isTty = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldTerm) == 0;
    if (isTty) {
        termios noEcho = oldTerm;
        noEcho.c_lflag &= ~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &noEcho);
    }
    std::getline(std::cin, pw);
    if (isTty) tcsetattr(STDIN_FILENO, TCSANOW, &oldTerm);
#endif

    std::cout << '\n';   // the user's Enter wasn't echoed, so move to the next line
    return pw;
}

// Hashes a password using libsodium's password hashing functions.
inline std::string hashPassword(const std::string& plain) {
    char out[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(out, plain.c_str(), plain.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        throw std::runtime_error("Password hashing failed (out of memory)");
    }
    return std::string(out);
}

inline bool verifyPassword(const std::string& storedHash, const std::string& plain) {
    return crypto_pwhash_str_verify(storedHash.c_str(), plain.c_str(), plain.size()) == 0;
}