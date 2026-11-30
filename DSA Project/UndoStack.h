#ifndef UNDO_STACK_H
#define UNDO_STACK_H

#include <string>

using namespace std;

// Forward declarations to avoid circular includes
class WarehouseGraph;
class ProductAVLTree;
class RobotFleet;

// Module 8: Manual stack for undoing quantity updates, blocked pathways, and maintenance changes.

enum UndoOperationType {
    OP_QUANTITY_UPDATE = 1,
    OP_BLOCK_PATHWAY = 2,
    OP_MAINTENANCE_CHANGE = 3
};

// Stack node storing one reversible admin action for Module 8
struct UndoRecord {
    UndoOperationType type;

    // Fields for OP_QUANTITY_UPDATE
    string productId;
    string rackId;
    int oldQuantity;
    int newQuantity;

    // Fields for OP_BLOCK_PATHWAY
    string locId1;
    string locId2;
    string oldPathStatus; // "OPEN"

    // Fields for OP_MAINTENANCE_CHANGE
    string robotId;
    string oldRobotStatus; // "Available" or "Unavailable"

    UndoRecord* next;

    UndoRecord()
        : type(OP_QUANTITY_UPDATE), oldQuantity(0), newQuantity(0), next(nullptr) {}
};

// Linked-list stack storing reversible administrative operations
class UndoStack {
private:
    UndoRecord* topNode;
    int count;

    // Prints a single UndoRecord in human-readable form
    void printRecord(const UndoRecord* record) const;

public:
    UndoStack();
    ~UndoStack();

    // Prevent accidental shallow copying of raw pointers
    UndoStack(const UndoStack&) = delete;
    UndoStack& operator=(const UndoStack&) = delete;

    bool isEmpty() const;
    int getSize() const;
    const UndoRecord* getTopNode() const { return topNode; }

    // Push reversible operations onto the top of the stack
    void pushQuantityUpdate(const string& productId, const string& rackId,
                            int oldQty, int newQty);
    void pushBlockPathway(const string& loc1, const string& loc2,
                          const string& oldStatus);
    void pushMaintenanceChange(const string& robotId, const string& oldStatus);

    // Displays the top entry without removing it
    void displayTop() const;

    // Displays all entries from top to bottom without modifying the stack
    void displayAll() const;

    // Attempts to undo the top operation; returns true if undone and popped,
    // false if rejected (in which case the entry remains on the stack).
    bool undoTop(WarehouseGraph& graph, ProductAVLTree& inventory, RobotFleet& fleet);

    // Discards the top entry without applying any undo
    bool discardTop();

    // Frees all stack nodes
    void clear();
};

#endif // UNDO_STACK_H
