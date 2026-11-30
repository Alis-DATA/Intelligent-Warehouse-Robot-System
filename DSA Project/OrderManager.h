#ifndef ORDER_MANAGER_H
#define ORDER_MANAGER_H

#include <string>

using namespace std;

class ProductAVLTree;
class RobotFleet;
struct PickingPlan;

// Module 3: Customer orders linked list and FCFS pending order queue.

enum OrderStatus {
    ORDER_PENDING = 1,
    ORDER_RESERVED = 2,
    ORDER_ASSIGNED = 3,
    ORDER_PARTIALLY_FULFILLED = 4,
    ORDER_COMPLETED = 5,
    ORDER_CANCELLED = 6
};

// Linked list node representing one requested product inside an order
struct OrderItem {
    string productId;
    int requiredQuantity;
    int deliveredQuantity;
    OrderItem* next;

    OrderItem(const string& pid, int reqQty)
        : productId(pid), requiredQuantity(reqQty), deliveredQuantity(0), next(nullptr) {}

    int getRemainingQuantity() const {
        int rem = requiredQuantity - deliveredQuantity;
        return (rem > 0) ? rem : 0;
    }
};

// Stores one customer order, its item list, status, and active picking plan
struct Order {
    string orderId;
    string customerId;
    OrderStatus status;
    OrderItem* itemsHead;
    PickingPlan* activePlan; // Owned by Order when assigned
    Order* next;

    Order(const string& oid, const string& cid);
    ~Order();

    bool hasAnyDelivery() const;
    bool allItemsDelivered() const;
};

// Queue wrapper node for the pending orders linked list
struct OrderQueueNode {
    Order* order;
    OrderQueueNode* next;

    OrderQueueNode(Order* ord) : order(ord), next(nullptr) {}
};

// Manual FIFO queue for Pending orders (linked list with front & rear pointers)
class PendingOrderQueue {
private:
    OrderQueueNode* frontPtr;
    OrderQueueNode* rearPtr;
    int size;

public:
    PendingOrderQueue();
    ~PendingOrderQueue();

    PendingOrderQueue(const PendingOrderQueue&) = delete;
    PendingOrderQueue& operator=(const PendingOrderQueue&) = delete;

    bool isEmpty() const;
    int getSize() const;

    void enqueueRear(Order* order);
    void enqueueFront(Order* order); // Used when an assignment is cancelled and re-queued at front
    Order* dequeueFront();
    Order* peekFront() const;
    OrderQueueNode* getFrontNode() const;

    // Removes a specific order from anywhere in the queue (O(n) linear scan)
    bool removeOrder(const string& orderId);

    void displayQueue() const;
    void clear();
};

// Manages the master list of all orders and the pending FCFS queue
class OrderManager {
private:
    Order* ordersHead;
    int orderCount;
    PendingOrderQueue pendingQueue;

    // Removes an order from both the pending queue and master list (used when file parsing finds 0 valid items)
    void discardInvalidOrder(const string& orderId);

public:
    OrderManager();
    ~OrderManager();

    OrderManager(const OrderManager&) = delete;
    OrderManager& operator=(const OrderManager&) = delete;

    // File loading (enqueues Pending orders in file order)
    bool loadOrdersFromFile(const string& filepath, const ProductAVLTree& inventory);

    // Order creation & modification
    Order* createOrder(const string& orderId, const string& customerId);
    bool addProductToOrder(const string& orderId, const string& productId,
                           int quantity, const ProductAVLTree& inventory);
    Order* searchOrder(const string& orderId) const;

    // Queue accessors
    PendingOrderQueue& getPendingQueue();
    const PendingOrderQueue& getPendingQueue() const;
    void enqueuePendingOrder(Order* order);
    void removeCancelledFromQueue(); // Sweeps queue to ensure no cancelled orders remain

    // Cancellation & status updates
    bool cancelOrder(const string& orderId, ProductAVLTree& inventory, RobotFleet& fleet);
    void updateOrderStatus(Order* order, OrderStatus newStatus);

    // Display operations
    void displayOrderDetails(const string& orderId) const;
    void displayAllOrders() const;
    void displayOrdersByStatus(OrderStatus statusFilter) const;
    void displayPendingAndCompletedOrders() const;
    Order* getOrdersHead() const;

    static string statusToString(OrderStatus st);
    void clear();
};

#endif // ORDER_MANAGER_H
