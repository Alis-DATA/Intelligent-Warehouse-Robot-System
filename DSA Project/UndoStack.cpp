#include "UndoStack.h"
#include "WarehouseGraph.h"
#include "ProductInventory.h"
#include "RobotFleet.h"
#include <iostream>

using namespace std;

// UndoStack implements a manual linked-list stack for Module 8 undo history.

UndoStack::UndoStack() : topNode(nullptr), count(0) {}

UndoStack::~UndoStack() {
    clear();
}

void UndoStack::clear() {
    while (topNode != nullptr) {
        UndoRecord* next = topNode->next;
        delete topNode;
        topNode = next;
    }
    count = 0;
}

bool UndoStack::isEmpty() const {
    return topNode == nullptr;
}

int UndoStack::getSize() const {
    return count;
}

void UndoStack::pushQuantityUpdate(const string& productId, const string& rackId,
                                     int oldQty, int newQty) {
    UndoRecord* rec = new UndoRecord();
    rec->type = OP_QUANTITY_UPDATE;
    rec->productId = productId;
    rec->rackId = rackId;
    rec->oldQuantity = oldQty;
    rec->newQuantity = newQty;
    rec->next = topNode;
    topNode = rec;
    ++count;
}

void UndoStack::pushBlockPathway(const string& loc1, const string& loc2,
                                 const string& oldStatus) {
    UndoRecord* rec = new UndoRecord();
    rec->type = OP_BLOCK_PATHWAY;
    rec->locId1 = loc1;
    rec->locId2 = loc2;
    rec->oldPathStatus = oldStatus;
    rec->next = topNode;
    topNode = rec;
    ++count;
}

void UndoStack::pushMaintenanceChange(const string& robotId, const string& oldStatus) {
    UndoRecord* rec = new UndoRecord();
    rec->type = OP_MAINTENANCE_CHANGE;
    rec->robotId = robotId;
    rec->oldRobotStatus = oldStatus;
    rec->next = topNode;
    topNode = rec;
    ++count;
}

void UndoStack::printRecord(const UndoRecord* record) const {
    if (record == nullptr) {
        return;
    }
    if (record->type == OP_QUANTITY_UPDATE) {
        cout << "[Manual Quantity Update] Product: " << record->productId
                  << ", Rack: " << record->rackId
                  << ", Old Qty: " << record->oldQuantity
                  << " -> New Qty: " << record->newQuantity << "\n";
    } else if (record->type == OP_BLOCK_PATHWAY) {
        cout << "[Block Pathway] " << record->locId1 << " <-> " << record->locId2
                  << " (Old Status: " << record->oldPathStatus << ")\n";
    } else if (record->type == OP_MAINTENANCE_CHANGE) {
        cout << "[Robot Maintenance Change] Robot: " << record->robotId
                  << " (Old Status: " << record->oldRobotStatus << ")\n";
    }
}

void UndoStack::displayTop() const {
    if (topNode == nullptr) {
        cout << "Undo history stack is empty.\n";
        return;
    }
    cout << "Most recent operation (Top of Stack):\n  ";
    printRecord(topNode);
}

void UndoStack::displayAll() const {
    if (topNode == nullptr) {
        cout << "Undo history stack is empty.\n";
        return;
    }
    cout << "\n--- Undo History Stack (" << count << " entries, Top to Bottom) ---\n";
    UndoRecord* curr = topNode;
    int idx = 1;
    while (curr != nullptr) {
        cout << " " << idx << ". ";
        printRecord(curr);
        curr = curr->next;
        ++idx;
    }
}

bool UndoStack::undoTop(WarehouseGraph& graph, ProductAVLTree& inventory, RobotFleet& fleet) {
    if (topNode == nullptr) {
        cout << "Undo stack is empty. Nothing to undo.\n";
        return false;
    }

    UndoRecord* top = topNode;

    if (top->type == OP_QUANTITY_UPDATE) {
        ProductNode* prod = inventory.searchProduct(top->productId);
        RackEntry* rack = inventory.findRackEntry(prod, top->rackId);
        if (prod == nullptr || rack == nullptr) {
            cout << "Undo REJECTED: Product '" << top->productId << "' or rack '"
                      << top->rackId << "' no longer exists. Entry kept on stack.\n";
            return false;
        }
        if (top->oldQuantity < rack->reservedQuantity) {
            cout << "Undo REJECTED: Restored quantity (" << top->oldQuantity
                      << ") would be lower than current reserved quantity ("
                      << rack->reservedQuantity << "). Entry kept on stack.\n";
            return false;
        }
        int dummyOld = 0;
        if (!inventory.updateRackQuantity(top->productId, top->rackId, top->oldQuantity, dummyOld)) {
            cout << "Undo REJECTED: Failed to restore rack quantity. Entry kept on stack.\n";
            return false;
        }
        cout << "Undone: Restored " << top->productId << " at rack " << top->rackId
                  << " from " << dummyOld << " back to " << top->oldQuantity << ".\n";
    } else if (top->type == OP_BLOCK_PATHWAY) {
        if (!graph.pathwayExists(top->locId1, top->locId2)) {
            cout << "Undo REJECTED: Pathway " << top->locId1 << " <-> " << top->locId2
                      << " was removed from the graph. Entry kept on stack.\n";
            return false;
        }
        if (!graph.isPathwayOpen(top->locId1, top->locId2)) {
            graph.reopenPathway(top->locId1, top->locId2);
        }
        cout << "Undone: Reopened pathway " << top->locId1 << " <-> " << top->locId2 << ".\n";
    } else if (top->type == OP_MAINTENANCE_CHANGE) {
        Robot* robot = fleet.findRobot(top->robotId);
        if (robot == nullptr) {
            cout << "Undo REJECTED: Robot '" << top->robotId
                      << "' no longer exists. Entry kept on stack.\n";
            return false;
        }
        if (!robot->getAssignedTask().empty() ||
            robot->getStatus() == ROBOT_ASSIGNED ||
            robot->getStatus() == ROBOT_CHARGING ||
            robot->getStatus() == ROBOT_WAITING_CHARGING) {
            cout << "Undo REJECTED: Robot '" << top->robotId
                      << "' currently has an active task or is charging/waiting. Entry kept on stack.\n";
            return false;
        }
        RobotStatus restoredStatus;
        if (!Robot::parseStatus(top->oldRobotStatus, restoredStatus)) {
            cout << "Undo REJECTED: Stored status '" << top->oldRobotStatus
                      << "' is invalid. Entry kept on stack.\n";
            return false;
        }
        robot->setStatus(restoredStatus);
        cout << "Undone: Restored robot '" << top->robotId << "' status to "
                  << top->oldRobotStatus << ".\n";
    }

    // Pop the successfully undone entry
    topNode = top->next;
    delete top;
    --count;
    return true;
}

bool UndoStack::discardTop() {
    if (topNode == nullptr) {
        cout << "Undo stack is empty. Nothing to discard.\n";
        return false;
    }
    UndoRecord* popped = topNode;
    cout << "Discarded top undo entry: ";
    printRecord(popped);
    topNode = popped->next;
    delete popped;
    --count;
    return true;
}
