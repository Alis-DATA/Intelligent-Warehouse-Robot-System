#include "OrderManager.h"
#include "ProductInventory.h"
#include "RobotFleet.h"
#include "PickingPlanner.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <iomanip>

using namespace std;

// Order holds customer order items and its active picking plan.

Order::Order(const string& oid, const string& cid)
    : orderId(oid), customerId(cid), status(ORDER_PENDING),
      itemsHead(nullptr), activePlan(nullptr), next(nullptr) {}

Order::~Order() {
    OrderItem* curr = itemsHead;
    while (curr != nullptr) {
        OrderItem* nextItem = curr->next;
        delete curr;
        curr = nextItem;
    }
    itemsHead = nullptr;
    delete activePlan;
    activePlan = nullptr;
}

bool Order::hasAnyDelivery() const {
    OrderItem* curr = itemsHead;
    while (curr != nullptr) {
        if (curr->deliveredQuantity > 0) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

bool Order::allItemsDelivered() const {
    if (itemsHead == nullptr) {
        return false;
    }
    OrderItem* curr = itemsHead;
    while (curr != nullptr) {
        if (curr->deliveredQuantity < curr->requiredQuantity) {
            return false;
        }
        curr = curr->next;
    }
    return true;
}

// PendingOrderQueue implements an FCFS FIFO linked list with front and rear pointers.

PendingOrderQueue::PendingOrderQueue() : frontPtr(nullptr), rearPtr(nullptr), size(0) {}

PendingOrderQueue::~PendingOrderQueue() {
    clear();
}

void PendingOrderQueue::clear() {
    while (frontPtr != nullptr) {
        OrderQueueNode* next = frontPtr->next;
        delete frontPtr;
        frontPtr = next;
    }
    rearPtr = nullptr;
    size = 0;
}

bool PendingOrderQueue::isEmpty() const {
    return frontPtr == nullptr;
}

int PendingOrderQueue::getSize() const {
    return size;
}

void PendingOrderQueue::enqueueRear(Order* order) {
    if (order == nullptr) {
        return;
    }
    // Prevent duplicate entry for the same order
    OrderQueueNode* check = frontPtr;
    while (check != nullptr) {
        if (check->order->orderId == order->orderId) {
            return;
        }
        check = check->next;
    }

    OrderQueueNode* node = new OrderQueueNode(order);
    if (rearPtr == nullptr) {
        frontPtr = rearPtr = node;
    } else {
        rearPtr->next = node;
        rearPtr = node;
    }
    ++size;
}

void PendingOrderQueue::enqueueFront(Order* order) {
    if (order == nullptr) {
        return;
    }
    // Remove if already present so it moves cleanly to front
    removeOrder(order->orderId);

    OrderQueueNode* node = new OrderQueueNode(order);
    node->next = frontPtr;
    frontPtr = node;
    if (rearPtr == nullptr) {
        rearPtr = node;
    }
    ++size;
}

Order* PendingOrderQueue::dequeueFront() {
    if (frontPtr == nullptr) {
        return nullptr;
    }
    OrderQueueNode* popped = frontPtr;
    Order* ord = popped->order;
    frontPtr = frontPtr->next;
    if (frontPtr == nullptr) {
        rearPtr = nullptr;
    }
    delete popped;
    --size;
    return ord;
}

Order* PendingOrderQueue::peekFront() const {
    return (frontPtr != nullptr) ? frontPtr->order : nullptr;
}

OrderQueueNode* PendingOrderQueue::getFrontNode() const {
    return frontPtr;
}

bool PendingOrderQueue::removeOrder(const string& orderId) {
    OrderQueueNode* curr = frontPtr;
    OrderQueueNode* prev = nullptr;
    while (curr != nullptr) {
        if (curr->order->orderId == orderId) {
            if (prev == nullptr) {
                frontPtr = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == rearPtr) {
                rearPtr = prev;
            }
            delete curr;
            --size;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

void PendingOrderQueue::displayQueue() const {
    if (frontPtr == nullptr) {
        cout << "Pending order queue is empty (size: 0).\n";
        return;
    }
    cout << "\n--- Pending Order Queue (Front -> Rear, Size: " << size << ") ---\n";
    OrderQueueNode* curr = frontPtr;
    int pos = 1;
    while (curr != nullptr) {
        Order* ord = curr->order;
        cout << pos << ". " << ord->orderId << " (Customer: " << ord->customerId << ") | Items: ";
        OrderItem* item = ord->itemsHead;
        if (item == nullptr) {
            cout << "(none)";
        }
        while (item != nullptr) {
            cout << item->productId << " x " << item->requiredQuantity;
            if (item->deliveredQuantity > 0) {
                cout << " [delivered: " << item->deliveredQuantity << "]";
            }
            if (item->next != nullptr) {
                cout << ", ";
            }
            item = item->next;
        }
        cout << "\n";
        curr = curr->next;
        ++pos;
    }
}

// OrderManager handles order creation, file loading, search, and cancellation.

OrderManager::OrderManager() : ordersHead(nullptr), orderCount(0) {}

OrderManager::~OrderManager() {
    clear();
}

void OrderManager::clear() {
    pendingQueue.clear();
    Order* curr = ordersHead;
    while (curr != nullptr) {
        Order* next = curr->next;
        delete curr;
        curr = next;
    }
    ordersHead = nullptr;
    orderCount = 0;
}

string OrderManager::statusToString(OrderStatus st) {
    switch (st) {
    case ORDER_PENDING:
        return "Pending";
    case ORDER_RESERVED:
        return "Reserved";
    case ORDER_ASSIGNED:
        return "Assigned";
    case ORDER_PARTIALLY_FULFILLED:
        return "Partially Fulfilled";
    case ORDER_COMPLETED:
        return "Completed";
    case ORDER_CANCELLED:
        return "Cancelled";
    default:
        return "Unknown";
    }
}

Order* OrderManager::searchOrder(const string& orderId) const {
    Order* curr = ordersHead;
    while (curr != nullptr) {
        if (curr->orderId == orderId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

Order* OrderManager::createOrder(const string& orderId, const string& customerId) {
    if (!Utils::isValidOrderId(orderId)) {
        cout << "Error: Invalid Order ID '" << orderId << "' (expected O + digits).\n";
        return nullptr;
    }
    if (!Utils::isValidCustomerId(customerId)) {
        cout << "Error: Invalid Customer ID '" << customerId << "' (expected CU + digits).\n";
        return nullptr;
    }
    if (searchOrder(orderId) != nullptr) {
        cout << "Error: Duplicate Order ID '" << orderId << "' rejected.\n";
        return nullptr;
    }

    Order* ord = new Order(orderId, customerId);
    if (ordersHead == nullptr) {
        ordersHead = ord;
    } else {
        Order* tail = ordersHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = ord;
    }
    ++orderCount;
    pendingQueue.enqueueRear(ord);
    return ord;
}

bool OrderManager::addProductToOrder(const string& orderId, const string& productId,
                                     int quantity, const ProductAVLTree& inventory) {
    Order* ord = searchOrder(orderId);
    if (ord == nullptr) {
        cout << "Error: Order '" << orderId << "' not found.\n";
        return false;
    }
    if (ord->status != ORDER_PENDING) {
        cout << "Error: Items can only be added to a Pending order (current status: "
                  << statusToString(ord->status) << ").\n";
        return false;
    }
    if (inventory.searchProduct(productId) == nullptr) {
        cout << "Error: Product '" << productId << "' does not exist in inventory.\n";
        return false;
    }
    if (quantity <= 0) {
        cout << "Error: Item quantity must be positive.\n";
        return false;
    }

    // Merge quantities if the same product already exists in this order
    OrderItem* curr = ord->itemsHead;
    while (curr != nullptr) {
        if (curr->productId == productId) {
            curr->requiredQuantity += quantity;
            return true;
        }
        curr = curr->next;
    }

    OrderItem* newItem = new OrderItem(productId, quantity);
    if (ord->itemsHead == nullptr) {
        ord->itemsHead = newItem;
    } else {
        OrderItem* tail = ord->itemsHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = newItem;
    }
    return true;
}

void OrderManager::discardInvalidOrder(const string& orderId) {
    pendingQueue.removeOrder(orderId);
    Order* curr = ordersHead;
    Order* prev = nullptr;
    while (curr != nullptr) {
        if (curr->orderId == orderId) {
            if (prev == nullptr) {
                ordersHead = curr->next;
            } else {
                prev->next = curr->next;
            }
            delete curr;
            --orderCount;
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

bool OrderManager::loadOrdersFromFile(const string& filepath, const ProductAVLTree& inventory) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open orders file '" << filepath << "'.\n";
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
            cout << "Warning: Skipping malformed order line: " << trimmed << "\n";
            continue;
        }

        Order* ord = createOrder(parts[0], parts[1]);
        if (ord == nullptr) {
            continue;
        }

        // Parse comma-separated ProductID:Qty pairs dynamically (no fixed item limit)
        const string& itemsSpec = parts[2];
        int pos = 0;
        bool addedAny = false;
        int specLen = static_cast<int>(itemsSpec.length());
        while (pos <= specLen) {
            size_t comma = itemsSpec.find(',', static_cast<size_t>(pos));
            string token;
            if (comma == string::npos) {
                token = Utils::trim(itemsSpec.substr(pos));
            } else {
                token = Utils::trim(itemsSpec.substr(pos, static_cast<int>(comma) - pos));
            }
            if (!token.empty()) {
                string kv[2];
                int kvCount = Utils::splitString(token, ':', kv, 2);
                int qty = 0;
                if (kvCount == 2 && Utils::tryParseInt(kv[1], qty)) {
                    if (addProductToOrder(ord->orderId, kv[0], qty, inventory)) {
                        addedAny = true;
                    }
                } else {
                    cout << "Warning: Skipping invalid item token '" << token
                              << "' in order " << ord->orderId << ".\n";
                }
            }
            if (comma == string::npos) {
                break;
            }
            pos = static_cast<int>(comma) + 1;
        }
        if (addedAny) {
            ++loaded;
        } else {
            cout << "Warning: Order " << ord->orderId
                      << " rejected because it contains no valid items.\n";
            discardInvalidOrder(ord->orderId);
        }
    }
    file.close();
    cout << "Loaded " << loaded << " orders from " << filepath << ".\n";
    return true;
}

PendingOrderQueue& OrderManager::getPendingQueue() {
    return pendingQueue;
}

const PendingOrderQueue& OrderManager::getPendingQueue() const {
    return pendingQueue;
}

void OrderManager::enqueuePendingOrder(Order* order) {
    if (order != nullptr && order->status == ORDER_PENDING) {
        pendingQueue.enqueueRear(order);
    }
}

void OrderManager::removeCancelledFromQueue() {
    // Sweep queue and remove any order whose status is no longer ORDER_PENDING
    OrderQueueNode* curr = pendingQueue.getFrontNode();
    while (curr != nullptr) {
        OrderQueueNode* nextNode = curr->next;
        if (curr->order->status != ORDER_PENDING) {
            pendingQueue.removeOrder(curr->order->orderId);
        }
        curr = nextNode;
    }
}

bool OrderManager::cancelOrder(const string& orderId, ProductAVLTree& inventory, RobotFleet& fleet) {
    Order* ord = searchOrder(orderId);
    if (ord == nullptr) {
        cout << "Error: Order '" << orderId << "' not found.\n";
        return false;
    }
    if (ord->status == ORDER_CANCELLED) {
        cout << "Order '" << orderId << "' is already Cancelled.\n";
        return false;
    }
    if (ord->status == ORDER_PARTIALLY_FULFILLED || ord->status == ORDER_COMPLETED) {
        cout << "Error: Orders with status '" << statusToString(ord->status)
                  << "' cannot be cancelled.\n";
        return false;
    }
    if (ord->hasAnyDelivery() || (ord->activePlan != nullptr && ord->activePlan->hasAnyCollectedStop())) {
        cout << "Error: Order '" << orderId << "' has already started deliveries/trips and cannot be cancelled.\n";
        return false;
    }

    if (ord->status == ORDER_PENDING) {
        pendingQueue.removeOrder(ord->orderId);
    } else if (ord->status == ORDER_RESERVED || ord->status == ORDER_ASSIGNED) {
        inventory.releaseAllReservationsForOrder(ord->orderId);
        if (ord->activePlan != nullptr) {
            fleet.releaseRobot(ord->activePlan->robotId);
            delete ord->activePlan;
            ord->activePlan = nullptr;
        }
    }

    ord->status = ORDER_CANCELLED;
    cout << "Order '" << orderId << "' has been cancelled.\n";
    return true;
}

void OrderManager::updateOrderStatus(Order* order, OrderStatus newStatus) {
    if (order == nullptr) {
        return;
    }
    order->status = newStatus;
    if (newStatus != ORDER_PENDING) {
        pendingQueue.removeOrder(order->orderId);
    }
}

void OrderManager::displayOrderDetails(const string& orderId) const {
    Order* ord = searchOrder(orderId);
    if (ord == nullptr) {
        cout << "Order '" << orderId << "' not found.\n";
        return;
    }
    cout << "\nOrder ID    : " << ord->orderId << "\n";
    cout << "Customer ID : " << ord->customerId << "\n";
    cout << "Status      : " << statusToString(ord->status) << "\n";
    if (ord->activePlan != nullptr) {
        cout << "Robot       : " << ord->activePlan->robotId << "\n";
    }
    cout << "Items       :\n";
    OrderItem* item = ord->itemsHead;
    if (item == nullptr) {
        cout << "  (no items)\n";
    }
    while (item != nullptr) {
        cout << "  - " << item->productId
                  << " | Required: " << item->requiredQuantity
                  << " | Delivered: " << item->deliveredQuantity << "\n";
        item = item->next;
    }
}

void OrderManager::displayAllOrders() const {
    if (ordersHead == nullptr) {
        cout << "No orders in system.\n";
        return;
    }
    cout << "\n--- All Customer Orders (" << orderCount << ") ---\n";
    Order* curr = ordersHead;
    while (curr != nullptr) {
        cout << left << setw(8) << curr->orderId
                  << setw(8) << curr->customerId
                  << setw(21) << statusToString(curr->status) << "| ";
        OrderItem* item = curr->itemsHead;
        while (item != nullptr) {
            cout << item->productId << ":" << item->deliveredQuantity << "/" << item->requiredQuantity;
            if (item->next != nullptr) {
                cout << ", ";
            }
            item = item->next;
        }
        cout << "\n";
        curr = curr->next;
    }
}

void OrderManager::displayOrdersByStatus(OrderStatus statusFilter) const {
    int count = 0;
    Order* curr = ordersHead;
    while (curr != nullptr) {
        if (curr->status == statusFilter) {
            ++count;
            cout << " - " << curr->orderId << " (Customer: " << curr->customerId << ") : ";
            OrderItem* item = curr->itemsHead;
            while (item != nullptr) {
                cout << item->productId << " x " << item->requiredQuantity;
                if (item->deliveredQuantity > 0) {
                    cout << " (delivered " << item->deliveredQuantity << ")";
                }
                if (item->next != nullptr) {
                    cout << ", ";
                }
                item = item->next;
            }
            cout << "\n";
        }
        curr = curr->next;
    }
    if (count == 0) {
        cout << "  (none)\n";
    }
}

void OrderManager::displayPendingAndCompletedOrders() const {
    cout << "\n--- Pending Orders ---\n";
    displayOrdersByStatus(ORDER_PENDING);
    cout << "\n--- Completed Orders ---\n";
    displayOrdersByStatus(ORDER_COMPLETED);
}

Order* OrderManager::getOrdersHead() const {
    return ordersHead;
}
