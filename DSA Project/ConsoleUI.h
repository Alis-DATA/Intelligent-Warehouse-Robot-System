#ifndef CONSOLE_UI_H
#define CONSOLE_UI_H

#include <string>

using namespace std;

// Helper functions for plain-text console menus and section headers.
namespace ConsoleUI {

    // Initializes the console output state
    void initialize();

    // Flushes terminal output before exiting
    void resetColors();

    // Prints a blank line separator between screens
    void printBlankLine();

    // Prints the main title menu (Start Program / Exit)
    void drawMainTitleScreen();

    // Prints a banner title line
    void printBanner(const string& text, int width = 62);

    // Prints a clean section heading
    void printSectionHeader(const string& title, int width = 62);

    // Prints whether the quick-insertion menu is expanded or collapsed
    void printQuickMenuHint(bool expanded);

    // Prints an AVL tree node label inside brackets
    void printTreeNode(const string& label);

}

#endif
