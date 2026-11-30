#ifndef UTILS_H
#define UTILS_H

#include <string>

using namespace std;

// Utility helpers for string trimming, numeric parsing, ID checks, and safe input.
namespace Utils {

    // Removes leading and trailing whitespace characters from a string
    string trim(const string& text);

    // Converts a string to uppercase for case-insensitive keyword comparisons
    string toUpper(const string& text);

    // Splits a line by a single delimiter character into a caller-provided array.
    // Returns the number of extracted fields (up to maxParts).
    int splitString(const string& line, char delimiter, string parts[], int maxParts);

    // Validates entity ID formats specified in Global Rules (Section 1)
    bool isValidLocationId(const string& id);   // L + digits (e.g., L01)
    bool isValidRackId(const string& id);       // RK + digits (e.g., RK04)
    bool isValidProductId(const string& id);    // P + digits (e.g., P101)
    bool isValidRobotId(const string& id);      // RB + digits (e.g., RB01)
    bool isValidChargerId(const string& id);    // C + digits (e.g., C01)
    bool isValidOrderId(const string& id);      // O + digits (e.g., O101)
    bool isValidCustomerId(const string& id);   // CU + digits (e.g., CU12)

    // Safe numeric parsing helpers (return false on invalid format)
    bool tryParseInt(const string& text, int& outValue);
    bool tryParseDouble(const string& text, double& outValue);

    // Console input helpers with strict validation so bad input never crashes
    string readLinePrompt(const string& prompt);
    int readIntInRange(const string& prompt, int minVal, int maxVal);
    double readDoubleInRange(const string& prompt, double minVal, double maxVal);
    bool readYesNo(const string& prompt);

    // Resolves a data file path from either "data/..." or "../data/..."
    string resolveDataFilePath(const string& filename);

}

#endif
