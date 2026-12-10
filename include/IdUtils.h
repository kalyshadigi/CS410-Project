#ifndef IT_UTIL_H
#define IT_UTIL_H

#include <optional>
#include <string>

namespace ids{

    constexpr int LOAN_DAYS = 14;
    constexpr int HOLD_PICKUP_DAYS = 7;

    enum Platform{
        PC = 1,
        PS4 = 2,
        PS5 = 3,
        XBOX_ONE = 4,
        XBOX_SERIES = 5,
        SWITCH = 6,
        SWITCH2 = 7,
        OTHER = 8
    };

    inline bool isDigitChar(char c) { return c >= '0' && c <= '9'; }
    inline bool isSpaceChar(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
    inline char toLowerChar(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

    struct CopyId{
        int base = 0;
        int copy = 0;

    };

    inline bool allDigits(const std::string& s){
        if(s.empty() || s.size() > 9){
            return false;
        }
        for(char c : s){
            if(!isDigitChar(c)){
                return false;
            }
        }
        return true;
    }

    inline int pow10(int d){
        int r = 1;
        while(d-- > 0){
            r *= 10;
        }
        return r;
    }

    inline int digitsAfterPrefix(int prefix){
        if(prefix == 1 || prefix == 2){
            return 4;
        }
        if(prefix >=31 && prefix <= 38){
            return 3;
        }
        return -1;
    }

    inline bool rangeFor(int prefix, int& low, int& high){
        int d = digitsAfterPrefix(prefix);
        if(d < 0){
            return false;
        }
        int start = prefix * pow10(d);
        low = start + 1;
        high = start + pow10(d) - 1;
        return true;
    }

    inline bool isValidBaseId(int id){
        int first = id / 10000;
        if(first == 1 || first == 2){
            return id >= 10001 && id <= 29999 && id % 10000 != 0;
        }
        if(first == 3){
            int platform = (id / 1000) % 10;
            return platform >= 1 && platform <= 8 && id % 1000 != 0;
        }
        return false;
    }

    inline int prefixOf(int baseId){
        int first = baseId / 10000;
        return first == 3 ? 30 + (baseId / 1000) % 10: first;
    }

    inline std::optional<int> parseBaseId(const std::string& text){
        if(!allDigits(text)){
            return std::nullopt;
        }
        int id = std::stoi(text);
        if(!isValidBaseId(id)){
            return std::nullopt;
        }
        return id;
    }

    inline std::optional<CopyId> parseCopyId(const std::string& text){
        size_t dash = text.find('-');
        if(dash == std::string::npos){
            return std::nullopt;
        }
        std::string left = text.substr(0, dash);
        std::string right = text.substr(dash+1);
        auto base = parseBaseId(left);
        if(!base || !allDigits(right)){
            return std::nullopt;
        }
        int copy = std::stoi(right);
        if(copy < 1){
            return std::nullopt;
        }
        return CopyId{*base, copy};
    }

    inline std::optional<CopyId> parseAnyId(const std::string& text){
        if(text.find('-') != std::string::npos){
            return parseCopyId(text);
        }
        auto base = parseBaseId(text);
        if(!base){
            return std::nullopt;
        }
        return CopyId{*base, 0};
    }

    // Games: 3 P SSS -> the last 3 digits (serial) identify the title on every platform
    inline bool isGameId(int baseId) { return baseId / 10000 == 3; }
    inline int gameSerial(int baseId) { return baseId % 1000; }
    inline int makeGameId(int platform, int serial) { return 30000 + platform * 1000 + serial; }

    // "  Hollow   KNIGHT " -> "hollow knight" (case and extra spaces ignored)
    inline std::string normalizeTitle(const std::string& title) {
        std::string out;
        bool pendingSpace = false;
        for (char c : title) {
            if (isSpaceChar(c)) {
                pendingSpace = !out.empty();
            } else {
                if (pendingSpace) out += ' ';
                pendingSpace = false;
                out += toLowerChar(c);
            }
        }
        return out;
    }

    inline std::string formatCopyId(int base, int copyNum){
        return std::to_string(base) + "-" + std::to_string(copyNum);
    }

    inline int platformFromName(const std::string& name){
        std::string key;
        for(char c : name){
            if(!isSpaceChar(c)){
                key += toLowerChar(c);
            }
        }
        if (key.size() == 1 && key[0] >= '1' && key[0] <= '8') return key[0] - '0';
        if (key == "pc") return PC;
        if (key == "ps4" || key == "playstation4") return PS4;
        if (key == "ps5" || key == "playstation5") return PS5;
        if (key == "xboxone") return XBOX_ONE;
        if (key.rfind("xboxseries", 0) == 0) return XBOX_SERIES;     // Series X / Series S
        if (key == "switch2" || key == "nintendoswitch2") return SWITCH2;
        if (key == "switch" || key == "nintendoswitch") return SWITCH;
        return OTHER;
    }
}

#endif