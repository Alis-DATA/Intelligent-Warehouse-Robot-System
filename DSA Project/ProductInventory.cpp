#include "ProductInventory.h"
#include "WarehouseGraph.h"
#include "ConsoleUI.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <climits>

using namespace std;

// ProductAVLTree manages products in a balanced AVL tree and linked rack/reservation lists.

ProductAVLTree::ProductAVLTree() : root(nullptr), productCount(0) {}

ProductAVLTree::~ProductAVLTree() {
    clear();
}

void ProductAVLTree::clear() {
    destroyTree(root);
    root = nullptr;
    productCount = 0;
}

void ProductAVLTree::destroyReservationList(ReservationRecord* head) {
    while (head != nullptr) {
        ReservationRecord* next = head->next;
        delete head;
        head = next;
    }
}

void ProductAVLTree::destroyRackList(RackEntry* head) {
    while (head != nullptr) {
        destroyReservationList(head->reservationsHead);
        RackEntry* next = head->next;
        delete head;
        head = next;
    }
}

void ProductAVLTree::destroyTree(ProductNode* node) {
    if (node == nullptr) {
        return;
    }
    destroyTree(node->left);
    destroyTree(node->right);
    destroyRackList(node->racksHead);
    delete node;
}

int ProductAVLTree::getHeight(const ProductNode* node) const {
    return (node == nullptr) ? 0 : node->height;
}

int ProductAVLTree::getBalanceFactor(const ProductNode* node) const {
    if (node == nullptr) {
        return 0;
    }
    return getHeight(node->left) - getHeight(node->right);
}

void ProductAVLTree::updateHeight(ProductNode* node) {
    if (node == nullptr) {
        return;
    }
    int leftH = getHeight(node->left);
    int rightH = getHeight(node->right);
    node->height = 1 + (leftH > rightH ? leftH : rightH);
}

ProductNode* ProductAVLTree::rotateRight(ProductNode* y) {
    ProductNode* x = y->left;
    ProductNode* t2 = x->right;

    x->right = y;
    y->left = t2;

    updateHeight(y);
    updateHeight(x);
    return x;
}

ProductNode* ProductAVLTree::rotateLeft(ProductNode* x) {
    ProductNode* y = x->right;
    ProductNode* t2 = y->left;

    y->left = x;
    x->right = t2;

    updateHeight(x);
    updateHeight(y);
    return y;
}

ProductNode* ProductAVLTree::balanceNode(ProductNode* node) {
    if (node == nullptr) {
        return nullptr;
    }
    updateHeight(node);
    int balance = getBalanceFactor(node);

    // Left-Left case
    if (balance > 1 && getBalanceFactor(node->left) >= 0) {
        return rotateRight(node);
    }
    // Left-Right case
    if (balance > 1 && getBalanceFactor(node->left) < 0) {
        node->left = rotateLeft(node->left);
        return rotateRight(node);
    }
    // Right-Right case
    if (balance < -1 && getBalanceFactor(node->right) <= 0) {
        return rotateLeft(node);
    }
    // Right-Left case
    if (balance < -1 && getBalanceFactor(node->right) > 0) {
        node->right = rotateRight(node->right);
        return rotateLeft(node);
    }
    return node;
}

ProductNode* ProductAVLTree::insertNode(ProductNode* node, const string& pid,
                                        const string& name, double weight,
                                        int reorder, bool& inserted) {
    if (node == nullptr) {
        inserted = true;
        ++productCount;
        return new ProductNode(pid, name, weight, reorder);
    }
    if (pid < node->productId) {
        node->left = insertNode(node->left, pid, name, weight, reorder, inserted);
    } else if (pid > node->productId) {
        node->right = insertNode(node->right, pid, name, weight, reorder, inserted);
    } else {
        inserted = false; // Duplicate ProductID rejected
        return node;
    }
    return balanceNode(node);
}

ProductNode* ProductAVLTree::findMinNode(ProductNode* node) const {
    ProductNode* curr = node;
    while (curr != nullptr && curr->left != nullptr) {
        curr = curr->left;
    }
    return curr;
}

ProductNode* ProductAVLTree::deleteNode(ProductNode* node, const string& pid,
                                        bool& deleted, bool& blockedByReservation) {
    if (node == nullptr) {
        return nullptr;
    }

    if (pid < node->productId) {
        node->left = deleteNode(node->left, pid, deleted, blockedByReservation);
    } else if (pid > node->productId) {
        node->right = deleteNode(node->right, pid, deleted, blockedByReservation);
    } else {
        // Check if any rack holds an active reservation for this product
        if (hasAnyReservation(node)) {
            blockedByReservation = true;
            deleted = false;
            return node;
        }

        if (node->left == nullptr || node->right == nullptr) {
            ProductNode* child = (node->left != nullptr) ? node->left : node->right;
            destroyRackList(node->racksHead);
            delete node;
            --productCount;
            deleted = true;
            return child;
        } else {
            // Node with two children: transfer inorder successor's payload and rack list
            ProductNode* succ = findMinNode(node->right);
            destroyRackList(node->racksHead);
            node->productId = succ->productId;
            node->name = succ->name;
            node->unitWeight = succ->unitWeight;
            node->reorderLevel = succ->reorderLevel;
            node->racksHead = succ->racksHead;
            succ->racksHead = nullptr; // Ownership transferred to `node`

            bool dummyDeleted = false;
            bool dummyBlocked = false;
            node->right = deleteNode(node->right, succ->productId, dummyDeleted, dummyBlocked);
            deleted = true;
        }
    }

    return balanceNode(node);
}

ProductNode* ProductAVLTree::searchNode(ProductNode* node, const string& pid) const {
    while (node != nullptr) {
        if (pid == node->productId) {
            return node;
        }
        node = (pid < node->productId) ? node->left : node->right;
    }
    return nullptr;
}

bool ProductAVLTree::insertProduct(const string& pid, const string& name,
                                   double weight, int reorderLevel) {
    if (!Utils::isValidProductId(pid)) {
        cout << "Error: Invalid Product ID '" << pid << "' (expected P + digits).\n";
        return false;
    }
    if (Utils::trim(name).empty()) {
        cout << "Error: Product name cannot be empty.\n";
        return false;
    }
    if (weight <= 0.0) {
        cout << "Error: Unit weight must be greater than 0.\n";
        return false;
    }
    if (reorderLevel < 0) {
        cout << "Error: Reorder level cannot be negative.\n";
        return false;
    }

    bool inserted = false;
    root = insertNode(root, pid, Utils::trim(name), weight, reorderLevel, inserted);
    if (!inserted) {
        cout << "Error: Product ID '" << pid << "' already exists.\n";
    }
    return inserted;
}

bool ProductAVLTree::deleteProduct(const string& pid) {
    bool deleted = false;
    bool blockedByReservation = false;
    root = deleteNode(root, pid, deleted, blockedByReservation);
    if (blockedByReservation) {
        cout << "Error: Cannot delete product '" << pid
                  << "' because one or more racks hold active reservations for it.\n";
        return false;
    }
    if (!deleted) {
        cout << "Error: Product '" << pid << "' not found.\n";
        return false;
    }
    return true;
}

ProductNode* ProductAVLTree::searchProduct(const string& pid) const {
    return searchNode(root, pid);
}

int ProductAVLTree::getProductCount() const {
    return productCount;
}

RackEntry* ProductAVLTree::findRackEntry(const ProductNode* product, const string& rackId) const {
    if (product == nullptr) {
        return nullptr;
    }
    RackEntry* curr = product->racksHead;
    while (curr != nullptr) {
        if (curr->rackId == rackId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

bool ProductAVLTree::addRackEntry(const string& pid, const string& rackId,
                                  int initialQty, const WarehouseGraph& graph) {
    ProductNode* prod = searchProduct(pid);
    if (prod == nullptr) {
        cout << "Error: Product '" << pid << "' does not exist.\n";
        return false;
    }
    if (!graph.rackExists(rackId)) {
        cout << "Error: Rack '" << rackId << "' does not exist in racks.txt.\n";
        return false;
    }
    if (findRackEntry(prod, rackId) != nullptr) {
        cout << "Error: Rack '" << rackId << "' is already registered for product '" << pid << "'.\n";
        return false;
    }
    if (initialQty < 0) {
        cout << "Error: Initial quantity cannot be negative.\n";
        return false;
    }

    RackEntry* entry = new RackEntry(rackId, initialQty);
    if (prod->racksHead == nullptr) {
        prod->racksHead = entry;
    } else {
        RackEntry* tail = prod->racksHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = entry;
    }
    return true;
}

bool ProductAVLTree::updateRackQuantity(const string& pid, const string& rackId,
                                        int newTotalQty, int& outOldQty) {
    ProductNode* prod = searchProduct(pid);
    if (prod == nullptr) {
        cout << "Error: Product '" << pid << "' does not exist.\n";
        return false;
    }
    RackEntry* rack = findRackEntry(prod, rackId);
    if (rack == nullptr) {
        cout << "Error: Rack '" << rackId << "' does not hold product '" << pid << "'.\n";
        return false;
    }
    if (newTotalQty < 0) {
        cout << "Error: New quantity cannot be negative.\n";
        return false;
    }
    if (newTotalQty < rack->reservedQuantity) {
        cout << "Error: New quantity (" << newTotalQty
                  << ") cannot be lower than reserved quantity (" << rack->reservedQuantity << ").\n";
        return false;
    }
    outOldQty = rack->totalQuantity;
    rack->totalQuantity = newTotalQty;
    return true;
}

bool ProductAVLTree::removeRackEntry(const string& pid, const string& rackId) {
    ProductNode* prod = searchProduct(pid);
    if (prod == nullptr) {
        cout << "Error: Product '" << pid << "' does not exist.\n";
        return false;
    }
    RackEntry* curr = prod->racksHead;
    RackEntry* prev = nullptr;
    while (curr != nullptr) {
        if (curr->rackId == rackId) {
            if (curr->totalQuantity != 0 || curr->reservedQuantity != 0) {
                cout << "Error: Rack entry '" << rackId
                          << "' can only be removed when totalQuantity == 0 and reservedQuantity == 0.\n";
                return false;
            }
            if (prev == nullptr) {
                prod->racksHead = curr->next;
            } else {
                prev->next = curr->next;
            }
            destroyReservationList(curr->reservationsHead);
            delete curr;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    cout << "Error: Rack '" << rackId << "' not found for product '" << pid << "'.\n";
    return false;
}

int ProductAVLTree::calculateTotalStock(const ProductNode* product) const {
    if (product == nullptr) {
        return 0;
    }
    int sum = 0;
    RackEntry* curr = product->racksHead;
    while (curr != nullptr) {
        sum += curr->totalQuantity;
        curr = curr->next;
    }
    return sum;
}

int ProductAVLTree::calculateAvailableStock(const ProductNode* product) const {
    if (product == nullptr) {
        return 0;
    }
    int sum = 0;
    RackEntry* curr = product->racksHead;
    while (curr != nullptr) {
        sum += curr->getAvailableQuantity();
        curr = curr->next;
    }
    return sum;
}

bool ProductAVLTree::hasAnyReservation(const ProductNode* product) const {
    if (product == nullptr) {
        return false;
    }
    RackEntry* curr = product->racksHead;
    while (curr != nullptr) {
        if (curr->reservedQuantity > 0 || curr->reservationsHead != nullptr) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

bool ProductAVLTree::addReservation(const string& pid, const string& rackId,
                                    const string& orderId, int qty) {
    if (qty <= 0) {
        return false;
    }
    ProductNode* prod = searchProduct(pid);
    RackEntry* rack = findRackEntry(prod, rackId);
    if (rack == nullptr || rack->getAvailableQuantity() < qty) {
        return false;
    }

    // Merge if order already has a reservation record on this rack
    ReservationRecord* rec = rack->reservationsHead;
    while (rec != nullptr) {
        if (rec->orderId == orderId) {
            rec->quantity += qty;
            rack->reservedQuantity += qty;
            return true;
        }
        rec = rec->next;
    }

    ReservationRecord* newRec = new ReservationRecord(orderId, qty);
    if (rack->reservationsHead == nullptr) {
        rack->reservationsHead = newRec;
    } else {
        ReservationRecord* tail = rack->reservationsHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = newRec;
    }
    rack->reservedQuantity += qty;
    return true;
}

bool ProductAVLTree::consumeReservation(const string& pid, const string& rackId,
                                        const string& orderId, int qty) {
    if (qty <= 0) {
        return false;
    }
    ProductNode* prod = searchProduct(pid);
    RackEntry* rack = findRackEntry(prod, rackId);
    if (rack == nullptr || rack->totalQuantity < qty || rack->reservedQuantity < qty) {
        return false;
    }

    ReservationRecord* curr = rack->reservationsHead;
    ReservationRecord* prev = nullptr;
    while (curr != nullptr) {
        if (curr->orderId == orderId) {
            if (curr->quantity < qty) {
                return false;
            }
            curr->quantity -= qty;
            rack->reservedQuantity -= qty;
            rack->totalQuantity -= qty;
            if (curr->quantity == 0) {
                if (prev == nullptr) {
                    rack->reservationsHead = curr->next;
                } else {
                    prev->next = curr->next;
                }
                delete curr;
            }
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

int ProductAVLTree::getOrderReservationOnRack(const RackEntry* rack, const string& orderId) const {
    if (rack == nullptr) {
        return 0;
    }
    ReservationRecord* curr = rack->reservationsHead;
    while (curr != nullptr) {
        if (curr->orderId == orderId) {
            return curr->quantity;
        }
        curr = curr->next;
    }
    return 0;
}

int ProductAVLTree::releaseOrderReservationOnRack(RackEntry* rack, const string& orderId) {
    if (rack == nullptr) {
        return 0;
    }
    ReservationRecord* curr = rack->reservationsHead;
    ReservationRecord* prev = nullptr;
    while (curr != nullptr) {
        if (curr->orderId == orderId) {
            int released = curr->quantity;
            rack->reservedQuantity -= released;
            if (rack->reservedQuantity < 0) {
                rack->reservedQuantity = 0;
            }
            if (prev == nullptr) {
                rack->reservationsHead = curr->next;
            } else {
                prev->next = curr->next;
            }
            delete curr;
            return released;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

// Local manual stack node for iterative AVL traversal without STL
struct ProductTraversalNode {
    ProductNode* treeNode;
    ProductTraversalNode* next;
    ProductTraversalNode(ProductNode* tn, ProductTraversalNode* nx) : treeNode(tn), next(nx) {}
};

void ProductAVLTree::releaseAllReservationsForOrder(const string& orderId) {
    if (root == nullptr) {
        return;
    }
    ProductTraversalNode* stackTop = new ProductTraversalNode(root, nullptr);
    while (stackTop != nullptr) {
        ProductTraversalNode* popped = stackTop;
        ProductNode* currProd = popped->treeNode;
        stackTop = stackTop->next;
        delete popped;

        RackEntry* rack = currProd->racksHead;
        while (rack != nullptr) {
            releaseOrderReservationOnRack(rack, orderId);
            rack = rack->next;
        }

        if (currProd->left != nullptr) {
            stackTop = new ProductTraversalNode(currProd->left, stackTop);
        }
        if (currProd->right != nullptr) {
            stackTop = new ProductTraversalNode(currProd->right, stackTop);
        }
    }
}

void ProductAVLTree::freeAllocationList(RackAllocationNode* head) {
    while (head != nullptr) {
        RackAllocationNode* next = head->next;
        delete head;
        head = next;
    }
}

int ProductAVLTree::allocateRacksForProduct(const string& pid, int requestedQty,
                                            const string& refLocId, const WarehouseGraph& graph,
                                            RackAllocationNode*& outListHead) const {
    outListHead = nullptr;
    if (requestedQty <= 0) {
        return 0;
    }
    ProductNode* prod = searchProduct(pid);
    if (prod == nullptr || prod->racksHead == nullptr) {
        return 0;
    }

    // Count candidate racks for this product
    int count = 0;
    RackEntry* r = prod->racksHead;
    while (r != nullptr) {
        ++count;
        r = r->next;
    }

    // Build parallel temporary arrays of rack info + Dijkstra distance from refLocId
    RackEntry** entries = new RackEntry*[count];
    string* locIds = new string[count];
    int* distances = new int[count];
    bool* used = new bool[count];

    r = prod->racksHead;
    for (int i = 0; i < count; ++i) {
        entries[i] = r;
        locIds[i] = graph.getRackLocation(r->rackId);
        used[i] = false;
        distances[i] = -1;
        if (!locIds[i].empty() && r->getAvailableQuantity() > 0) {
            RouteResult route = graph.findShortestRouteDijkstra(refLocId, locIds[i]);
            if (route.reachable) {
                distances[i] = route.totalDistance;
            }
        }
        r = r->next;
    }

    int remaining = requestedQty;
    int totalAllocated = 0;
    RackAllocationNode* tail = nullptr;

    while (remaining > 0) {
        // Step 1: check if at least one unused reachable rack can supply the entire remaining quantity
        int bestSingleIdx = -1;
        for (int i = 0; i < count; ++i) {
            if (!used[i] && distances[i] >= 0 && entries[i]->getAvailableQuantity() >= remaining) {
                if (bestSingleIdx == -1 ||
                    distances[i] < distances[bestSingleIdx] ||
                    (distances[i] == distances[bestSingleIdx] &&
                     entries[i]->getAvailableQuantity() > entries[bestSingleIdx]->getAvailableQuantity()) ||
                    (distances[i] == distances[bestSingleIdx] &&
                     entries[i]->getAvailableQuantity() == entries[bestSingleIdx]->getAvailableQuantity() &&
                     entries[i]->rackId < entries[bestSingleIdx]->rackId)) {
                    bestSingleIdx = i;
                }
            }
        }

        if (bestSingleIdx != -1) {
            used[bestSingleIdx] = true;
            RackAllocationNode* node = new RackAllocationNode(entries[bestSingleIdx]->rackId,
                                                              locIds[bestSingleIdx], remaining);
            if (outListHead == nullptr) {
                outListHead = tail = node;
            } else {
                tail->next = node;
                tail = node;
            }
            totalAllocated += remaining;
            remaining = 0;
            break;
        }

        // Step 2: no single rack covers all remaining; pick nearest reachable rack with available > 0
        int bestPartialIdx = -1;
        for (int i = 0; i < count; ++i) {
            if (!used[i] && distances[i] >= 0 && entries[i]->getAvailableQuantity() > 0) {
                if (bestPartialIdx == -1 ||
                    distances[i] < distances[bestPartialIdx] ||
                    (distances[i] == distances[bestPartialIdx] &&
                     entries[i]->getAvailableQuantity() > entries[bestPartialIdx]->getAvailableQuantity()) ||
                    (distances[i] == distances[bestPartialIdx] &&
                     entries[i]->getAvailableQuantity() == entries[bestPartialIdx]->getAvailableQuantity() &&
                     entries[i]->rackId < entries[bestPartialIdx]->rackId)) {
                    bestPartialIdx = i;
                }
            }
        }

        if (bestPartialIdx == -1) {
            break; // No more reachable racks with available stock
        }

        used[bestPartialIdx] = true;
        int take = entries[bestPartialIdx]->getAvailableQuantity();
        RackAllocationNode* node = new RackAllocationNode(entries[bestPartialIdx]->rackId,
                                                          locIds[bestPartialIdx], take);
        if (outListHead == nullptr) {
            outListHead = tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
        totalAllocated += take;
        remaining -= take;
    }

    delete[] used;
    delete[] distances;
    delete[] locIds;
    delete[] entries;
    return totalAllocated;
}

bool ProductAVLTree::loadProductsFromFile(const string& filepath) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open products file '" << filepath << "'.\n";
        return false;
    }

    string line;
    int loaded = 0;
    while (getline(file, line)) {
        string trimmed = Utils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        string parts[5];
        int count = Utils::splitString(trimmed, '|', parts, 5);
        if (count < 4) {
            cout << "Warning: Skipping malformed product line: " << trimmed << "\n";
            continue;
        }
        double weight = 0.0;
        int reorder = 0;
        if (!Utils::tryParseDouble(parts[2], weight) || !Utils::tryParseInt(parts[3], reorder)) {
            cout << "Warning: Invalid numeric values in product line: " << trimmed << "\n";
            continue;
        }
        if (insertProduct(parts[0], parts[1], weight, reorder)) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " products from " << filepath << ".\n";
    return true;
}

bool ProductAVLTree::loadInventoryFromFile(const string& filepath, const WarehouseGraph& graph) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open inventory file '" << filepath << "'.\n";
        return false;
    }

    string line;
    int loaded = 0;
    while (getline(file, line)) {
        string trimmed = Utils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        string parts[4];
        int count = Utils::splitString(trimmed, '|', parts, 4);
        if (count < 3) {
            cout << "Warning: Skipping malformed inventory line: " << trimmed << "\n";
            continue;
        }
        int qty = 0;
        if (!Utils::tryParseInt(parts[2], qty)) {
            cout << "Warning: Invalid quantity in inventory line: " << trimmed << "\n";
            continue;
        }
        if (addRackEntry(parts[0], parts[1], qty, graph)) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " inventory rack entries from " << filepath << ".\n";
    return true;
}

void ProductAVLTree::inorderDisplay(const ProductNode* node) const {
    if (node == nullptr) {
        return;
    }
    inorderDisplay(node->left);
    int total = calculateTotalStock(node);
    int avail = calculateAvailableStock(node);
    cout << left << setw(8) << node->productId
              << setw(26) << node->name
              << right << setw(8) << fixed << setprecision(1) << node->unitWeight << " kg"
              << setw(10) << node->reorderLevel
              << setw(10) << total
              << setw(12) << avail << "\n";
    inorderDisplay(node->right);
}

void ProductAVLTree::displayAllProducts() const {
    if (root == nullptr) {
        cout << "No products in inventory.\n";
        return;
    }
    cout << "\n--- Product Catalog (" << productCount << " Products, AVL In-Order) ---\n";
    cout << left << setw(8) << "ID"
              << setw(26) << "Name"
              << right << setw(11) << "Weight"
              << setw(10) << "Reorder"
              << setw(10) << "Total"
              << setw(12) << "Available" << "\n";
    cout << string(77, '-') << "\n";
    inorderDisplay(root);
}

void ProductAVLTree::displayProductRacks(const string& pid) const {
    ProductNode* prod = searchProduct(pid);
    if (prod == nullptr) {
        cout << "Product '" << pid << "' not found.\n";
        return;
    }
    cout << "\nProduct: " << prod->productId << " - " << prod->name
              << " (Weight: " << fixed << setprecision(1) << prod->unitWeight
              << " kg, Reorder Level: " << prod->reorderLevel << ")\n";
    cout << "Total Stock Across Racks    : " << calculateTotalStock(prod) << "\n";
    cout << "Available Stock Across Racks: " << calculateAvailableStock(prod) << "\n";

    if (prod->racksHead == nullptr) {
        cout << "No racks currently hold this product.\n";
        return;
    }
    cout << left << setw(10) << "RackID"
              << right << setw(10) << "Total"
              << setw(12) << "Reserved"
              << setw(12) << "Available" << "   Reservations\n";
    cout << string(65, '-') << "\n";

    RackEntry* curr = prod->racksHead;
    while (curr != nullptr) {
        cout << left << setw(10) << curr->rackId
                  << right << setw(10) << curr->totalQuantity
                  << setw(12) << curr->reservedQuantity
                  << setw(12) << curr->getAvailableQuantity() << "   ";
        ReservationRecord* rec = curr->reservationsHead;
        if (rec == nullptr) {
            cout << "(none)";
        } else {
            while (rec != nullptr) {
                cout << rec->orderId << ":" << rec->quantity;
                if (rec->next != nullptr) {
                    cout << ", ";
                }
                rec = rec->next;
            }
        }
        cout << "\n";
        curr = curr->next;
    }
}

void ProductAVLTree::inorderLowStockDisplay(const ProductNode* node, int& lowCount) const {
    if (node == nullptr) {
        return;
    }
    inorderLowStockDisplay(node->left, lowCount);
    int avail = calculateAvailableStock(node);
    if (avail < node->reorderLevel) {
        ++lowCount;
        cout << " - " << node->productId << " (" << node->name << "): Available = "
                  << avail << ", Reorder Level = " << node->reorderLevel << "\n";
    }
    inorderLowStockDisplay(node->right, lowCount);
}

void ProductAVLTree::displayLowStockProducts() const {
    cout << "\n--- Products Below Reorder Level ---\n";
    int lowCount = 0;
    inorderLowStockDisplay(root, lowCount);
    if (lowCount == 0) {
        cout << "All products meet or exceed their reorder levels.\n";
    }
}

void ProductAVLTree::printVisualTreeRecursive(const ProductNode* node, const string& prefix,
                                              bool isLeft, bool isRoot) const {
    if (node == nullptr) {
        return;
    }

    // Print right subtree first so the tree reads top-to-bottom sideways
    if (node->right != nullptr) {
        string rightPrefix = prefix;
        if (isRoot) {
            rightPrefix += "    ";
        } else if (isLeft) {
            rightPrefix += "|   ";
        } else {
            rightPrefix += "    ";
        }
        printVisualTreeRecursive(node->right, rightPrefix, false, false);
    }

    cout << prefix;
    if (!isRoot) {
        if (isLeft) {
            cout << "\\-- ";
        } else {
            cout << "/-- ";
        }
    }

    ostringstream label;
    label << node->productId << " (H:" << node->height
          << ", BF:" << getBalanceFactor(node)
          << ", Avail:" << calculateAvailableStock(node) << ")";
    ConsoleUI::printTreeNode(label.str());

    // Show rack summary beside the node
    cout << "  " << node->name << " [Racks: ";
    RackEntry* rk = node->racksHead;
    if (rk == nullptr) {
        cout << "none";
    } else {
        while (rk != nullptr) {
            cout << rk->rackId << ":" << rk->getAvailableQuantity();
            if (rk->next != nullptr) {
                cout << " -> ";
            }
            rk = rk->next;
        }
    }
    cout << "]\n";

    if (node->left != nullptr) {
        string leftPrefix = prefix;
        if (isRoot) {
            leftPrefix += "    ";
        } else if (isLeft) {
            leftPrefix += "    ";
        } else {
            leftPrefix += "|   ";
        }
        printVisualTreeRecursive(node->left, leftPrefix, true, false);
    }
}

void ProductAVLTree::displayVisualAVLTree() const {
    ConsoleUI::printSectionHeader("PRODUCT AVL TREE", 64);
    if (root == nullptr) {
        cout << "  (AVL tree is empty)\n";
        return;
    }
    cout << "  Legend: ";
    ConsoleUI::printTreeNode("ProductID (Height, BalanceFactor, Avail)");
    cout << " -> Linked Rack List\n\n";
    printVisualTreeRecursive(root, "  ", false, true);
    cout << "\n";
}
