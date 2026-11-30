#include "WarehouseSystem.h"
#include "PickingPlanner.h"
#include "ConsoleUI.h"
#include "Utils.h"
#include "Visualizer.h"
#include <iostream>

using namespace std;

WarehouseSystem::WarehouseSystem() : insertionMenuExpanded(false) {}

WarehouseSystem::~WarehouseSystem() {}

bool WarehouseSystem::loadAllData() {
    // Reset all modules cleanly before loading from files
    undoStack.clear();
    chargingManager.clear();
    orderManager.clear();
    fleet.clear();
    inventory.clear();
    graph.clear();

    ConsoleUI::printSectionHeader("LOADING EXTERNAL WAREHOUSE DATA FILES", 62);
    bool ok = true;
    ok &= graph.loadLocationsFromFile(Utils::resolveDataFilePath("locations.txt"));
    ok &= graph.loadPathwaysFromFile(Utils::resolveDataFilePath("pathways.txt"));
    ok &= graph.loadRacksFromFile(Utils::resolveDataFilePath("racks.txt"));
    ok &= inventory.loadProductsFromFile(Utils::resolveDataFilePath("products.txt"));
    ok &= inventory.loadInventoryFromFile(Utils::resolveDataFilePath("inventory.txt"), graph);
    ok &= chargingManager.loadChargersFromFile(Utils::resolveDataFilePath("chargers.txt"), graph);
    ok &= fleet.loadRobotsFromFile(Utils::resolveDataFilePath("robots.txt"), graph);
    ok &= orderManager.loadOrdersFromFile(Utils::resolveDataFilePath("orders.txt"), inventory);
    cout << "\n";
    return ok;
}

void WarehouseSystem::displayWorkspaceMenu() const {
    cout << "\n";
    ConsoleUI::printBanner("DSA PROJECT - WAREHOUSE FULFILLMENT WORKSPACE", 60);
    ConsoleUI::printQuickMenuHint(insertionMenuExpanded);

    if (insertionMenuExpanded) {
        cout << "\n--- Insertion Menu ---\n";
        cout << " I1. Add New Location            (Module 1)\n";
        cout << " I2. Add New Pathway             (Module 1)\n";
        cout << " I3. Insert New Product (AVL)    (Module 2)\n";
        cout << " I4. Add Rack Entry to Product   (Module 2)\n";
        cout << " I5. Add New Customer Order      (Module 3)\n";
        cout << " I6. Add Products to Order       (Module 3)\n";
        cout << " I7. Register New Robot          (Module 4)\n";
        cout << "  M. Collapse Insertion Menu\n";
    }

    cout << "\n--- Modules & System Operations ---\n";
    cout << "  1. Module 1: Warehouse Layout & Pathway Management\n";
    cout << "  2. Module 2: Product Inventory & AVL Tree Visualization\n";
    cout << "  3. Module 3: Customer Order Management\n";
    cout << "  4. Module 4: Robot Fleet Management\n";
    cout << "  5. Module 5: Intelligent Robot Assignment & Picking\n";
    cout << "  6. Module 6: Order Picking & Delivery Execution\n";
    cout << "  7. Module 7: Robot Battery & Charging Management\n";
    cout << "  8. Module 8: Operation History & Undo Management\n";
    cout << "  9. Reload All Data Files\n";
    cout << "  V. Launch 2D SFML Warehouse Visualizer & Animations\n";
    cout << "  0. Return to Main Title Screen\n";
}

void WarehouseSystem::runWorkspaceLoop() {
    while (true) {
        displayWorkspaceMenu();
        string raw = Utils::toUpper(Utils::readLinePrompt(
            "Select option (0-9, V for SFML Visualizer, M to toggle menu" +
            string(insertionMenuExpanded ? ", or I1-I7" : "") + "): "));

        if (raw == "M") {
            insertionMenuExpanded = !insertionMenuExpanded;
            continue;
        }
        if (raw == "V") {
            Visualizer vis;
            vis.runInteractive(*this);
            continue;
        }
        if (insertionMenuExpanded) {
            if (raw == "I1") { promptInsertLocation(); continue; }
            if (raw == "I2") { promptInsertPathway(); continue; }
            if (raw == "I3") { promptInsertProduct(); continue; }
            if (raw == "I4") { promptInsertRackEntry(); continue; }
            if (raw == "I5") { promptInsertOrder(); continue; }
            if (raw == "I6") { promptAddProductToOrder(); continue; }
            if (raw == "I7") { promptRegisterRobot(); continue; }
        }

        int choice = -1;
        if (!Utils::tryParseInt(raw, choice) || choice < 0 || choice > 9) {
            cout << "Invalid choice. Enter 0-9, 'V' for Visualizer, 'M' to toggle menu"
                      << (insertionMenuExpanded ? ", or I1-I7." : ".") << "\n";
            continue;
        }

        switch (choice) {
        case 1: handleModule1Menu(); break;
        case 2: handleModule2Menu(); break;
        case 3: handleModule3Menu(); break;
        case 4: handleModule4Menu(); break;
        case 5: handleModule5Menu(); break;
        case 6: handleModule6Menu(); break;
        case 7: handleModule7Menu(); break;
        case 8: handleModule8Menu(); break;
        case 9: loadAllData(); break;
        case 0: return;
        }
    }
}

void WarehouseSystem::run(bool startDirectly) {
    ConsoleUI::initialize();
    bool dataLoaded = startDirectly;

    if (startDirectly) {
        runWorkspaceLoop();
    }

    while (true) {
        ConsoleUI::drawMainTitleScreen();
        int mainChoice = Utils::readIntInRange("Select an option (1 = Start Program, 2 = Exit): ", 1, 2);
        if (mainChoice == 2) {
            cout << "\nExiting DSA Project. Cleaning up memory...\n";
            ConsoleUI::resetColors();
            return;
        }

        // Option 1: Start Program
        ConsoleUI::printBlankLine();
        if (!dataLoaded) {
            loadAllData();
            dataLoaded = true;
        }
        runWorkspaceLoop();
    }
}

// Shared insertion prompt helpers used by both the expandable menu and module submenus

void WarehouseSystem::promptInsertLocation() {
    string id = Utils::toUpper(Utils::readLinePrompt("Enter Location ID (e.g. L17): "));
    string type = Utils::readLinePrompt("Enter Type (RACK / PACKING / CHARGING): ");
    string name = Utils::readLinePrompt("Enter Location Name: ");
    if (graph.addLocationFromInput(id, type, name)) {
        cout << "Location '" << id << "' added.\n";
    }
}

void WarehouseSystem::promptInsertPathway() {
    string l1 = Utils::toUpper(Utils::readLinePrompt("Enter first Location ID: "));
    string l2 = Utils::toUpper(Utils::readLinePrompt("Enter second Location ID: "));
    int dist = Utils::readIntInRange("Enter positive distance: ", 1, 100000);
    if (graph.addPathway(l1, l2, dist, true)) {
        cout << "Pathway " << l1 << " <-> " << l2 << " (distance " << dist << ") added.\n";
    }
}

void WarehouseSystem::promptInsertProduct() {
    string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID (e.g. P113): "));
    string name = Utils::readLinePrompt("Enter Product Name: ");
    double wt = Utils::readDoubleInRange("Enter unit weight (kg): ", 0.01, 10000.0);
    int reorder = Utils::readIntInRange("Enter reorder level: ", 0, 1000000);
    if (inventory.insertProduct(pid, name, wt, reorder)) {
        cout << "Product '" << pid << "' inserted into AVL tree.\n";
    }
}

void WarehouseSystem::promptInsertRackEntry() {
    string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID: "));
    string rk = Utils::toUpper(Utils::readLinePrompt("Enter Rack ID (e.g. RK01): "));
    int qty = Utils::readIntInRange("Enter initial quantity: ", 0, 1000000);
    if (inventory.addRackEntry(pid, rk, qty, graph)) {
        cout << "Rack '" << rk << "' added to product '" << pid << "'.\n";
    }
}

void WarehouseSystem::promptInsertOrder() {
    string oid = Utils::toUpper(Utils::readLinePrompt("Enter Order ID (e.g. O111): "));
    string cid = Utils::toUpper(Utils::readLinePrompt("Enter Customer ID (e.g. CU15): "));
    Order* created = orderManager.createOrder(oid, cid);
    if (created != nullptr) {
        cout << "Order '" << oid << "' created and added to rear of pending queue.\n";
        do {
            string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID to add: "));
            int qty = Utils::readIntInRange("Enter quantity: ", 1, 100000);
            if (orderManager.addProductToOrder(oid, pid, qty, inventory)) {
                cout << "Added " << pid << " x " << qty << " to order '" << oid << "'.\n";
            }
        } while (Utils::readYesNo("Add another product to this order?"));
    }
}

void WarehouseSystem::promptAddProductToOrder() {
    string oid = Utils::toUpper(Utils::readLinePrompt("Enter Pending Order ID: "));
    do {
        string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID to add: "));
        int qty = Utils::readIntInRange("Enter quantity: ", 1, 100000);
        if (orderManager.addProductToOrder(oid, pid, qty, inventory)) {
            cout << "Added " << pid << " x " << qty << " to order '" << oid << "'.\n";
        }
    } while (Utils::readYesNo("Add another product to this order?"));
}

void WarehouseSystem::promptRegisterRobot() {
    string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID (e.g. RB07): "));
    string type = Utils::readLinePrompt("Enter Type (Picker / Carrier / Heavy-duty): ");
    string loc = Utils::toUpper(Utils::readLinePrompt("Enter current Location ID: "));
    double bat = Utils::readDoubleInRange("Enter battery level (0 - 100): ", 0.0, 100.0);
    double cap = Utils::readDoubleInRange("Enter max capacity (kg): ", 0.1, 1000.0);
    if (fleet.registerRobot(rid, type, loc, bat, cap, ROBOT_AVAILABLE, graph)) {
        cout << "Robot '" << rid << "' registered successfully.\n";
    }
}

void WarehouseSystem::handleModule1Menu() {
    while (true) {
        ConsoleUI::printSectionHeader("MODULE 1: WAREHOUSE LAYOUT & PATHWAYS", 62);
        cout << " 1. Display all locations and connections\n";
        cout << " 2. Add a new location\n";
        cout << " 3. Add a pathway between two locations\n";
        cout << " 4. Remove a pathway (delete edge)\n";
        cout << " 5. Block a pathway (undoable)\n";
        cout << " 6. Reopen a blocked pathway\n";
        cout << " 7. Search for a location by ID\n";
        cout << " 8. Check connectivity between two locations (BFS)\n";
        cout << " 9. Find shortest route between two locations (Dijkstra)\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-9): ", 0, 9);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            graph.displayAllLocations();
        } else if (choice == 2) {
            promptInsertLocation();
        } else if (choice == 3) {
            promptInsertPathway();
        } else if (choice == 4) {
            string l1 = Utils::toUpper(Utils::readLinePrompt("Enter first Location ID: "));
            string l2 = Utils::toUpper(Utils::readLinePrompt("Enter second Location ID: "));
            if (graph.removePathway(l1, l2)) {
                cout << "Pathway " << l1 << " <-> " << l2 << " removed.\n";
            }
        } else if (choice == 5) {
            string l1 = Utils::toUpper(Utils::readLinePrompt("Enter first Location ID: "));
            string l2 = Utils::toUpper(Utils::readLinePrompt("Enter second Location ID: "));
            if (graph.blockPathway(l1, l2)) {
                undoStack.pushBlockPathway(l1, l2, "OPEN");
                cout << "Pathway " << l1 << " <-> " << l2 << " is now BLOCKED (recorded for undo).\n";
            }
        } else if (choice == 6) {
            string l1 = Utils::toUpper(Utils::readLinePrompt("Enter first Location ID: "));
            string l2 = Utils::toUpper(Utils::readLinePrompt("Enter second Location ID: "));
            if (graph.reopenPathway(l1, l2)) {
                cout << "Pathway " << l1 << " <-> " << l2 << " reopened.\n";
            }
        } else if (choice == 7) {
            string id = Utils::toUpper(Utils::readLinePrompt("Enter Location ID to search: "));
            graph.displayLocationDetails(id);
        } else if (choice == 8) {
            string s = Utils::toUpper(Utils::readLinePrompt("Enter start Location ID: "));
            string e = Utils::toUpper(Utils::readLinePrompt("Enter end Location ID: "));
            if (!graph.locationExists(s) || !graph.locationExists(e)) {
                cout << "Error: Start or end location does not exist.\n";
            } else {
                bool conn = graph.areConnectedBFS(s, e);
                cout << "BFS Result: " << s << " and " << e << " are "
                          << (conn ? "CONNECTED" : "NOT CONNECTED") << " via open pathways.\n";
                if (conn && Utils::readYesNo("Animate reachable path in 2D SFML Visualizer?")) {
                    Visualizer vis;
                    vis.showRouteWindow(*this, s, e, true);
                }
            }
        } else if (choice == 9) {
            string s = Utils::toUpper(Utils::readLinePrompt("Enter start Location ID: "));
            string e = Utils::toUpper(Utils::readLinePrompt("Enter end Location ID: "));
            if (!graph.locationExists(s) || !graph.locationExists(e)) {
                cout << "Error: Start or end location does not exist.\n";
            } else {
                RouteResult route = graph.findShortestRouteDijkstra(s, e);
                route.display();
                if (route.reachable && Utils::readYesNo("Animate shortest route in 2D SFML Visualizer?")) {
                    Visualizer vis;
                    vis.showRouteWindow(*this, s, e, false);
                }
            }
        }
    }
}

void WarehouseSystem::handleModule2Menu() {
    while (true) {
        ConsoleUI::printSectionHeader("MODULE 2: PRODUCT INVENTORY & AVL TREE", 62);
        cout << " 1. Display all products (In-order table)\n";
        cout << " 2. Insert a new product\n";
        cout << " 3. Delete a product\n";
        cout << " 4. Search product by ID & display its racks\n";
        cout << " 5. Add a rack entry to a product\n";
        cout << " 6. Update product quantity in a rack (undoable)\n";
        cout << " 7. Remove an empty rack entry (total=0, reserved=0)\n";
        cout << " 8. Display products below reorder level\n";
        cout << " 9. Display visual AVL tree\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-9): ", 0, 9);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            inventory.displayAllProducts();
        } else if (choice == 2) {
            promptInsertProduct();
        } else if (choice == 3) {
            string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID to delete: "));
            if (inventory.deleteProduct(pid)) {
                cout << "Product '" << pid << "' deleted from AVL tree.\n";
            }
        } else if (choice == 4) {
            string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID to search: "));
            inventory.displayProductRacks(pid);
        } else if (choice == 5) {
            promptInsertRackEntry();
        } else if (choice == 6) {
            string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID: "));
            string rk = Utils::toUpper(Utils::readLinePrompt("Enter Rack ID: "));
            int newQty = Utils::readIntInRange("Enter new total quantity: ", 0, 1000000);
            int oldQty = 0;
            if (inventory.updateRackQuantity(pid, rk, newQty, oldQty)) {
                undoStack.pushQuantityUpdate(pid, rk, oldQty, newQty);
                cout << "Quantity updated (" << oldQty << " -> " << newQty
                          << ", recorded for undo).\n";
            }
        } else if (choice == 7) {
            string pid = Utils::toUpper(Utils::readLinePrompt("Enter Product ID: "));
            string rk = Utils::toUpper(Utils::readLinePrompt("Enter Rack ID: "));
            if (inventory.removeRackEntry(pid, rk)) {
                cout << "Rack entry '" << rk << "' removed from product '" << pid << "'.\n";
            }
        } else if (choice == 8) {
            inventory.displayLowStockProducts();
        } else if (choice == 9) {
            inventory.displayVisualAVLTree();
        }
    }
}

void WarehouseSystem::handleModule3Menu() {
    while (true) {
        ConsoleUI::printSectionHeader("MODULE 3: CUSTOMER ORDER MANAGEMENT", 62);
        cout << " 1. Display all orders\n";
        cout << " 2. Display pending order queue (Front -> Rear)\n";
        cout << " 3. Peek front order & queue size\n";
        cout << " 4. Display pending and completed orders\n";
        cout << " 5. Add a new customer order\n";
        cout << " 6. Add products to an existing Pending order\n";
        cout << " 7. Search for an order by ID\n";
        cout << " 8. Cancel an order\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-8): ", 0, 8);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            orderManager.displayAllOrders();
        } else if (choice == 2) {
            orderManager.getPendingQueue().displayQueue();
        } else if (choice == 3) {
            Order* front = orderManager.getPendingQueue().peekFront();
            cout << "Queue Size: " << orderManager.getPendingQueue().getSize() << "\n";
            if (front == nullptr) {
                cout << "Queue is empty.\n";
            } else {
                cout << "Front Order:\n";
                orderManager.displayOrderDetails(front->orderId);
            }
        } else if (choice == 4) {
            orderManager.displayPendingAndCompletedOrders();
        } else if (choice == 5) {
            promptInsertOrder();
        } else if (choice == 6) {
            promptAddProductToOrder();
        } else if (choice == 7) {
            string oid = Utils::toUpper(Utils::readLinePrompt("Enter Order ID to search: "));
            orderManager.displayOrderDetails(oid);
        } else if (choice == 8) {
            string oid = Utils::toUpper(Utils::readLinePrompt("Enter Order ID to cancel: "));
            orderManager.cancelOrder(oid, inventory, fleet);
        }
    }
}

void WarehouseSystem::handleModule4Menu() {
    while (true) {
        ConsoleUI::printSectionHeader("MODULE 4: ROBOT FLEET MANAGEMENT", 62);
        cout << " 1. Display all robots\n";
        cout << " 2. Display available robots\n";
        cout << " 3. Register a new robot\n";
        cout << " 4. Search for a robot by ID\n";
        cout << " 5. Update robot battery level\n";
        cout << " 6. Mark robot Unavailable for maintenance (undoable)\n";
        cout << " 7. Return robot from maintenance to Available (undoable)\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-7): ", 0, 7);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            fleet.displayAllRobots();
        } else if (choice == 2) {
            fleet.displayAvailableRobots();
        } else if (choice == 3) {
            promptRegisterRobot();
        } else if (choice == 4) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID to search: "));
            fleet.displayRobotDetails(rid);
        } else if (choice == 5) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID: "));
            double bat = Utils::readDoubleInRange("Enter new battery level (0 - 100): ", 0.0, 100.0);
            if (fleet.updateBatteryLevel(rid, bat)) {
                cout << "Updated battery of '" << rid << "' to " << bat << "%.\n";
            }
        } else if (choice == 6) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID for maintenance: "));
            string oldStatus;
            if (fleet.setMaintenanceUnavailable(rid, oldStatus)) {
                undoStack.pushMaintenanceChange(rid, oldStatus);
                cout << "Robot '" << rid << "' marked Unavailable (recorded for undo).\n";
            }
        } else if (choice == 7) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID returning from maintenance: "));
            string oldStatus;
            if (fleet.returnFromMaintenance(rid, oldStatus)) {
                undoStack.pushMaintenanceChange(rid, oldStatus);
                cout << "Robot '" << rid << "' returned to Available (recorded for undo).\n";
            }
        }
    }
}

void WarehouseSystem::handleModule5Menu() {
    PickingPlanner::runOrderAssignmentMenu(graph, inventory, fleet, orderManager);
}

void WarehouseSystem::handleModule6Menu() {
    cout << "\n--- Module 6: Order Picking & Delivery Execution ---\n";
    int activeCount = 0;
    Order* curr = orderManager.getOrdersHead();
    while (curr != nullptr) {
        if (curr->activePlan != nullptr && curr->activePlan->getNextUnexecutedTrip() != nullptr) {
            ++activeCount;
            cout << " - " << curr->orderId << " (Robot: " << curr->activePlan->robotId
                      << ", Status: " << OrderManager::statusToString(curr->status) << ")\n";
        }
        curr = curr->next;
    }

    if (activeCount == 0) {
        cout << "No orders currently have an active unexecuted picking plan.\n"
                  << "Use Module 5 first to assign a robot and generate a picking plan.\n";
        return;
    }

    string oid = Utils::toUpper(Utils::readLinePrompt("Enter Order ID to execute: "));
    Order* ord = orderManager.searchOrder(oid);
    if (ord == nullptr || ord->activePlan == nullptr) {
        cout << "Order '" << oid << "' does not have an active picking plan.\n";
        return;
    }
    if (Utils::readYesNo("Animate & execute next trip in 2D SFML Visualizer?")) {
        Visualizer vis;
        vis.showTripWindow(*this, ord);
        return;
    }
    PickingPlanner::runExecutionSubMenu(ord, graph, inventory, fleet, orderManager);
}

void WarehouseSystem::handleModule7Menu() {
    while (true) {
        cout << "\n--- Module 7: Robot Battery & Charging Management ---\n";
        cout << " 1. Display all charging stations (slots & queues)\n";
        cout << " 2. Identify robots requiring charging (< 20%)\n";
        cout << " 3. Find reachable charging station for a robot\n";
        cout << " 4. Send eligible robot to charge (or join queue)\n";
        cout << " 5. Complete charging for a robot\n";
        cout << " 6. Remove a robot from charging waiting queue\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-6): ", 0, 6);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            chargingManager.displayAllStations();
        } else if (choice == 2) {
            fleet.displayRobotsNeedingCharging();
        } else if (choice == 3) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID: "));
            chargingManager.findReachableStationInfo(rid, graph, fleet);
        } else if (choice == 4) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID to charge: "));
            chargingManager.sendRobotToCharge(rid, graph, fleet);
        } else if (choice == 5) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID completing charge: "));
            string stId = "";
            int freedSlot = -1;
            string promotedId = "";
            for (const ChargingStation* st = chargingManager.getStationsHead(); st != nullptr; st = st->next) {
                int sIdx = st->findRobotSlotIndex(rid);
                if (sIdx != -1) {
                    stId = st->stationId;
                    freedSlot = sIdx;
                    if (st->waitQueue.getFrontNode() != nullptr) {
                        promotedId = st->waitQueue.getFrontNode()->robotId;
                    }
                    break;
                }
            }
            if (chargingManager.completeChargingForRobot(rid, graph, fleet)) {
                if (Utils::readYesNo("View charging & queue update in 2D SFML Visualizer?")) {
                    Visualizer vis;
                    vis.showChargingWindow(*this, rid, promotedId, stId, freedSlot);
                }
            }
        } else if (choice == 6) {
            string rid = Utils::toUpper(Utils::readLinePrompt("Enter Robot ID to remove from queue: "));
            chargingManager.removeRobotFromQueue(rid, fleet);
        }
    }
}

void WarehouseSystem::handleModule8Menu() {
    while (true) {
        cout << "\n--- Module 8: Operation History & Undo Management ---\n";
        cout << " 1. Display most recent reversible operation (top of stack)\n";
        cout << " 2. Undo most recent eligible operation\n";
        cout << " 3. Discard top operation from stack\n";
        cout << " 4. Display all operations in undo stack\n";
        cout << " 0. Return to Main Menu\n";

        int choice = Utils::readIntInRange("Select option (0-4): ", 0, 4);
        if (choice == 0) {
            return;
        } else if (choice == 1) {
            undoStack.displayTop();
        } else if (choice == 2) {
            const UndoRecord* topRec = undoStack.getTopNode();
            string undoKind = "";
            string id1 = "";
            string id2 = "";
            if (topRec != nullptr) {
                if (topRec->type == OP_BLOCK_PATHWAY) {
                    undoKind = "EDGE";
                    id1 = topRec->locId1;
                    id2 = topRec->locId2;
                } else if (topRec->type == OP_QUANTITY_UPDATE) {
                    undoKind = "RACK";
                    id1 = topRec->rackId;
                } else if (topRec->type == OP_MAINTENANCE_CHANGE) {
                    undoKind = "ROBOT";
                    id1 = topRec->robotId;
                }
            }
            if (undoStack.undoTop(graph, inventory, fleet)) {
                if (!undoKind.empty() && Utils::readYesNo("Highlight undone change in 2D SFML Visualizer?")) {
                    Visualizer vis;
                    vis.showUndoWindow(*this, undoKind, id1, id2);
                }
            }
        } else if (choice == 3) {
            undoStack.discardTop();
        } else if (choice == 4) {
            undoStack.displayAll();
        }
    }
}
