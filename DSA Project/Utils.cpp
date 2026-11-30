#include "Utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cctype>

using namespace std;

namespace Utils {

    // Helper that checks whether every character from startIndex onward is a digit
    static bool hasOnlyDigitsFrom(const string& str, int startIndex) {
        int len = static_cast<int>(str.length());
        if (startIndex >= len) {
            return false;
        }
        for (int i = startIndex; i < len; ++i) {
            if (!isdigit(static_cast<unsigned char>(str[i]))) {
                return false;
            }
        }
        return true;
    }

    string trim(const string& text) {
        int len = static_cast<int>(text.length());
        int first = 0;
        while (first < len &&
               (text[first] == ' ' || text[first] == '\t' || text[first] == '\r' || text[first] == '\n')) {
            ++first;
        }
        if (first == len) {
            return "";
        }
        int last = len - 1;
        while (last > first &&
               (text[last] == ' ' || text[last] == '\t' || text[last] == '\r' || text[last] == '\n')) {
            --last;
        }
        return text.substr(first, last - first + 1);
    }

    string toUpper(const string& text) {
        string result = text;
        int len = static_cast<int>(result.length());
        for (int i = 0; i < len; ++i) {
            result[i] = static_cast<char>(toupper(static_cast<unsigned char>(result[i])));
        }
        return result;
    }

    int splitString(const string& line, char delimiter, string parts[], int maxParts) {
        int count = 0;
        int start = 0;
        int len = static_cast<int>(line.length());
        for (int i = 0; i <= len; ++i) {
            if (i == len || line[i] == delimiter) {
                if (count < maxParts) {
                    parts[count] = trim(line.substr(start, i - start));
                    ++count;
                }
                start = i + 1;
            }
        }
        return count;
    }

    // Location ID: 'L' followed by 1 or more digits
    bool isValidLocationId(const string& id) {
        if (id.length() < 2 || id[0] != 'L') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 1);
    }

    // Rack ID: "RK" followed by 1 or more digits
    bool isValidRackId(const string& id) {
        if (id.length() < 3 || id[0] != 'R' || id[1] != 'K') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 2);
    }

    // Product ID: 'P' followed by 1 or more digits
    bool isValidProductId(const string& id) {
        if (id.length() < 2 || id[0] != 'P') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 1);
    }

    // Robot ID: "RB" followed by 1 or more digits
    bool isValidRobotId(const string& id) {
        if (id.length() < 3 || id[0] != 'R' || id[1] != 'B') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 2);
    }

    // Charging station ID: 'C' followed directly by 1 or more digits (distinct from CU)
    bool isValidChargerId(const string& id) {
        if (id.length() < 2 || id[0] != 'C') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 1);
    }

    // Order ID: 'O' followed by 1 or more digits
    bool isValidOrderId(const string& id) {
        if (id.length() < 2 || id[0] != 'O') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 1);
    }

    // Customer ID: "CU" followed by 1 or more digits
    bool isValidCustomerId(const string& id) {
        if (id.length() < 3 || id[0] != 'C' || id[1] != 'U') {
            return false;
        }
        return hasOnlyDigitsFrom(id, 2);
    }

    bool tryParseInt(const string& text, int& outValue) {
        string cleaned = trim(text);
        if (cleaned.empty()) {
            return false;
        }
        istringstream iss(cleaned);
        int val = 0;
        iss >> val;
        if (iss.fail()) {
            return false;
        }
        // Ensure no trailing garbage characters remain
        char leftover = '\0';
        if (iss >> leftover) {
            return false;
        }
        outValue = val;
        return true;
    }

    bool tryParseDouble(const string& text, double& outValue) {
        string cleaned = trim(text);
        if (cleaned.empty()) {
            return false;
        }
        istringstream iss(cleaned);
        double val = 0.0;
        iss >> val;
        if (iss.fail()) {
            return false;
        }
        char leftover = '\0';
        if (iss >> leftover) {
            return false;
        }
        outValue = val;
        return true;
    }

    string readLinePrompt(const string& prompt) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) {
            cin.clear();
            return "";
        }
        return trim(line);
    }

    int readIntInRange(const string& prompt, int minVal, int maxVal) {
        while (true) {
            string input = readLinePrompt(prompt);
            int value = 0;
            if (tryParseInt(input, value) && value >= minVal && value <= maxVal) {
                return value;
            }
            cout << "Invalid input. Please enter an integer between "
                      << minVal << " and " << maxVal << ".\n";
        }
    }

    double readDoubleInRange(const string& prompt, double minVal, double maxVal) {
        while (true) {
            string input = readLinePrompt(prompt);
            double value = 0.0;
            if (tryParseDouble(input, value) && value >= minVal && value <= maxVal) {
                return value;
            }
            cout << "Invalid input. Please enter a number between "
                      << minVal << " and " << maxVal << ".\n";
        }
    }

    bool readYesNo(const string& prompt) {
        while (true) {
            string input = toUpper(readLinePrompt(prompt + " (Y/N): "));
            if (input == "Y" || input == "YES") {
                return true;
            }
            if (input == "N" || input == "NO") {
                return false;
            }
            cout << "Please enter Y or N.\n";
        }
    }

    string resolveDataFilePath(const string& filename) {
        // Check common relative locations depending on whether the program is
        // launched from Visual Studio ($(ProjectDir)), solution root, or x64/Debug.
        const int numCandidates = 5;
        string candidates[numCandidates] = {
            "data/" + filename,
            "../data/" + filename,
            "WarehouseFulfillmentSystem/data/" + filename,
            "../../data/" + filename,
            "../../WarehouseFulfillmentSystem/data/" + filename
        };
        for (int i = 0; i < numCandidates; ++i) {
            ifstream file(candidates[i].c_str());
            if (file.good()) {
                file.close();
                return candidates[i];
            }
        }
        return candidates[0];
    }

} // namespace Utils
