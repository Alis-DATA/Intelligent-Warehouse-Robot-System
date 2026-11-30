#ifndef WAREHOUSE_SYSTEM_H
#define WAREHOUSE_SYSTEM_H

#include "WarehouseGraph.h"
#include "ProductInventory.h"
#include "OrderManager.h"
#include "RobotFleet.h"
#include "ChargingManager.h"
#include "UndoStack.h"

using namespace std;

// Main controller that connects all 8 warehouse modules, loads startup data files,
// and drives the menu-based console interface.

class WarehouseSystem {
private:
    WarehouseGraph graph;
    ProductAVLTree inventory;
    OrderManager orderManager;
    RobotFleet fleet;
    ChargingManager chargingManager;
    UndoStack undoStack;
    bool insertionMenuExpanded;

    void handleModule1Menu();
    void handleModule2Menu();
    void handleModule3Menu();
    void handleModule4Menu();
    void handleModule5Menu();
    void handleModule6Menu();
    void handleModule7Menu();
    void handleModule8Menu();

    // Quick-insertion helpers accessible from the 3-line expandable menu
    void promptInsertLocation();
    void promptInsertPathway();
    void promptInsertProduct();
    void promptInsertRackEntry();
    void promptInsertOrder();
    void promptAddProductToOrder();
    void promptRegisterRobot();

    // Prints the main workspace menu and expandable quick-insert options
    void displayWorkspaceMenu() const;
    void runWorkspaceLoop();

public:
    WarehouseSystem();
    ~WarehouseSystem();

    // Loads all initial data from external files in data/
    bool loadAllData();

    // Runs the interactive console menu loop (set startDirectly=true when switching from SFML)
    void run(bool startDirectly = false);

    // Getters for the SFML Visualizer
    WarehouseGraph& getGraph() { return graph; }
    ProductAVLTree& getInventory() { return inventory; }
    OrderManager& getOrderManager() { return orderManager; }
    RobotFleet& getFleet() { return fleet; }
    ChargingManager& getChargingManager() { return chargingManager; }
    UndoStack& getUndoStack() { return undoStack; }
};

#endif // WAREHOUSE_SYSTEM_H
