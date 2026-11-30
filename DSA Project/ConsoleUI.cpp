#include "ConsoleUI.h"
#include <iostream>

using namespace std;

namespace ConsoleUI {

    // Prints a horizontal line of dashes
    static void printDashes(int count) {
        for (int i = 0; i < count; ++i) {
            cout << '-';
        }
        cout << "\n";
    }

    void initialize() {
        // Standard console I/O needs no special setup
    }

    void resetColors() {
        cout << flush;
    }

    void printBlankLine() {
        cout << "\n";
    }

    void printBanner(const string& text, int width) {
        printDashes(width);
        cout << "  " << text << "\n";
        printDashes(width);
    }

    void printSectionHeader(const string& title, int width) {
        cout << "\n";
        printDashes(width);
        cout << "  " << title << "\n";
        printDashes(width);
    }

    void printQuickMenuHint(bool expanded) {
        if (expanded) {
            cout << "[Menu: EXPANDED]  (Enter M to collapse)\n";
        } else {
            cout << "[Menu: COLLAPSED] (Enter M to expand insertion options)\n";
        }
    }

    void printTreeNode(const string& label) {
        cout << "[" << label << "]";
    }

    void drawMainTitleScreen() {
        cout << "\n";
        printDashes(60);
        cout << "  DSA PROJECT: INTELLIGENT WAREHOUSE FULFILLMENT SYSTEM\n";
        cout << "  CL2001 - Data Structures Semester Project\n";
        printDashes(60);
        cout << "  1. Start Program\n";
        cout << "  2. Exit\n";
        printDashes(60);
    }

}
