#ifndef PRODUCT_INVENTORY_H
#define PRODUCT_INVENTORY_H

#include <string>

using namespace std;

class WarehouseGraph;

// Module 2: Product inventory stored in an AVL tree with linked lists for racks and order reservations.

// Stores one order's reserved quantity inside a rack entry
struct ReservationRecord {
    string orderId;
    int quantity;
    ReservationRecord* next;

    ReservationRecord(const string& oid, int qty)
        : orderId(oid), quantity(qty), next(nullptr) {}
};

// Linked list node tracking a rack's stock and active order reservations
struct RackEntry {
    string rackId;
    int totalQuantity;
    int reservedQuantity;
    ReservationRecord* reservationsHead;
    RackEntry* next;

    RackEntry(const string& rkId, int totalQty)
        : rackId(rkId), totalQuantity(totalQty), reservedQuantity(0),
          reservationsHead(nullptr), next(nullptr) {}

    int getAvailableQuantity() const {
        return totalQuantity - reservedQuantity;
    }
};

// AVL tree node storing one product and its linked list of rack entries
struct ProductNode {
    string productId;
    string name;
    double unitWeight;
    int reorderLevel;

    RackEntry* racksHead;
    int height;
    ProductNode* left;
    ProductNode* right;

    ProductNode(const string& pid, const string& pName, double weight, int reorder)
        : productId(pid), name(pName), unitWeight(weight), reorderLevel(reorder),
          racksHead(nullptr), height(1), left(nullptr), right(nullptr) {}
};

// Represents one planned allocation from a specific rack (used by Module 5)
struct RackAllocationNode {
    string rackId;
    string locationId;
    int quantity;
    RackAllocationNode* next;

    RackAllocationNode(const string& rk, const string& loc, int qty)
        : rackId(rk), locationId(loc), quantity(qty), next(nullptr) {}
};

// AVL tree managing products, racks, reservations, and nearest-rack allocation
class ProductAVLTree {
private:
    ProductNode* root;
    int productCount;

    // AVL balance helpers
    int getHeight(const ProductNode* node) const;
    int getBalanceFactor(const ProductNode* node) const;
    void updateHeight(ProductNode* node);
    ProductNode* rotateRight(ProductNode* y);
    ProductNode* rotateLeft(ProductNode* x);
    ProductNode* balanceNode(ProductNode* node);

    // Recursive AVL operations
    ProductNode* insertNode(ProductNode* node, const string& pid, const string& name,
                            double weight, int reorder, bool& inserted);
    ProductNode* findMinNode(ProductNode* node) const;
    ProductNode* deleteNode(ProductNode* node, const string& pid, bool& deleted, bool& blockedByReservation);
    ProductNode* searchNode(ProductNode* node, const string& pid) const;

    // Recursive display & memory cleanup helpers
    void inorderDisplay(const ProductNode* node) const;
    void inorderLowStockDisplay(const ProductNode* node, int& lowCount) const;
    void printVisualTreeRecursive(const ProductNode* node, const string& prefix, bool isLeft, bool isRoot) const;
    void destroyTree(ProductNode* node);

    // Rack/reservation cleanup helpers
    static void destroyRackList(RackEntry* head);
    static void destroyReservationList(ReservationRecord* head);

public:
    ProductAVLTree();
    ~ProductAVLTree();

    ProductAVLTree(const ProductAVLTree&) = delete;
    ProductAVLTree& operator=(const ProductAVLTree&) = delete;

    // File loading
    bool loadProductsFromFile(const string& filepath);
    bool loadInventoryFromFile(const string& filepath, const WarehouseGraph& graph);

    // Product CRUD operations
    bool insertProduct(const string& pid, const string& name, double weight, int reorderLevel);
    bool deleteProduct(const string& pid);
    ProductNode* searchProduct(const string& pid) const;
    const ProductNode* getRoot() const { return root; }
    int getHeightPublic(const ProductNode* node) const { return getHeight(node); }
    int getBalanceFactorPublic(const ProductNode* node) const { return getBalanceFactor(node); }
    int getProductCount() const;

    // Rack entry management for a product
    RackEntry* findRackEntry(const ProductNode* product, const string& rackId) const;
    bool addRackEntry(const string& pid, const string& rackId, int initialQty, const WarehouseGraph& graph);
    bool updateRackQuantity(const string& pid, const string& rackId, int newTotalQty, int& outOldQty);
    bool removeRackEntry(const string& pid, const string& rackId);

    // Stock calculation helpers
    int calculateTotalStock(const ProductNode* product) const;
    int calculateAvailableStock(const ProductNode* product) const;
    bool hasAnyReservation(const ProductNode* product) const;

    // Reservation management (used by Modules 3, 5, 6)
    bool addReservation(const string& pid, const string& rackId,
                        const string& orderId, int qty);
    bool consumeReservation(const string& pid, const string& rackId,
                            const string& orderId, int qty);
    int releaseOrderReservationOnRack(RackEntry* rack, const string& orderId);
    void releaseAllReservationsForOrder(const string& orderId);
    int getOrderReservationOnRack(const RackEntry* rack, const string& orderId) const;

    // Deterministic rack allocation rule (Module 2 & Module 5)
    // Allocates up to requestedQty across reachable racks starting from refLocId.
    // Caller owns the returned RackAllocationNode linked list and must free it with freeAllocationList().
    int allocateRacksForProduct(const string& pid, int requestedQty, const string& refLocId,
                                const WarehouseGraph& graph, RackAllocationNode*& outListHead) const;
    static void freeAllocationList(RackAllocationNode* head);

    // Display operations
    void displayAllProducts() const;
    void displayVisualAVLTree() const;
    void displayProductRacks(const string& pid) const;
    void displayLowStockProducts() const;

    void clear();
};

#endif // PRODUCT_INVENTORY_H
