#ifndef PICKING_PLANNER_H
#define PICKING_PLANNER_H

#include "WarehouseGraph.h"
#include <string>

using namespace std;

class ProductAVLTree;
class RobotFleet;
class Robot;
class OrderManager;
struct Order;

// Modules 5 & 6: Picking plan generation, robot selection, and trip-by-trip execution.

// Single rack pickup stop inside a trip
struct TripStop {
    string rackId;
    string rackLocationId;
    string productId;
    int quantity;
    double unitWeight;
    RouteResult approachRoute; // Shortest path from previous stop/start to this rack
    bool collected;            // Prevents double deduction
    TripStop* next;

    TripStop(const string& rk, const string& loc, const string& pid,
             int qty, double weight)
        : rackId(rk), rackLocationId(loc), productId(pid), quantity(qty),
          unitWeight(weight), collected(false), next(nullptr) {}
};

// One round-trip from start location through rack stops to a packing station
struct Trip {
    int tripNumber;
    string startLocationId;
    string packingStationId;
    TripStop* stopsHead;
    RouteResult returnRoute; // Shortest path from last stop to packingStationId
    int tripDistance;
    double tripWeight;
    double estimatedBattery;
    bool executed;
    Trip* next;

    Trip(int num, const string& startLoc)
        : tripNumber(num), startLocationId(startLoc), stopsHead(nullptr),
          tripDistance(0), tripWeight(0.0), estimatedBattery(0.0),
          executed(false), next(nullptr) {}
    ~Trip();
};

// Complete multi-trip picking plan assigned to one order and robot
struct PickingPlan {
    string orderId;
    string robotId;
    Trip* tripsHead;
    int tripCount;
    int totalDistance;
    double totalEstimatedBattery;
    bool isPartialShortagePlan;

    PickingPlan(const string& oid, const string& rid);
    ~PickingPlan();

    PickingPlan(const PickingPlan&) = delete;
    PickingPlan& operator=(const PickingPlan&) = delete;

    Trip* getNextUnexecutedTrip() const;
    bool hasAnyCollectedStop() const;
    void displayPlan() const;
};

// Builds picking plans, picks the best robot, and executes/reroutes trips
class PickingPlanner {
private:
    // Verifies every edge in a RouteResult is still OPEN in the graph
    static bool verifyRouteStillOpen(const RouteResult& route, const WarehouseGraph& graph);

    // Computes distance & leg-by-leg battery consumption for a single Trip
    static bool computeTripMetrics(Trip* trip, const Robot* robot, const WarehouseGraph& graph);

public:
    // Checks stock availability for all remaining items of an order.
    // Returns true if 100% of remaining quantities can be allocated across reachable racks.
    // Sets outAnyStockAvailable = true if at least 1 unit is available across any item.
    static bool checkOrderStockAvailability(const Order* order, const string& refLocId,
                                            const WarehouseGraph& graph,
                                            const ProductAVLTree& inventory,
                                            bool& outAnyStockAvailable,
                                            bool verboseReport);

    // Fleet-aware stock availability check: verifies each remaining item can be allocated
    // and reached from at least one Available robot (or fallback graph location if none are Available).
    static bool checkOrderStockAcrossFleet(const Order* order,
                                           const WarehouseGraph& graph,
                                           const ProductAVLTree& inventory,
                                           const RobotFleet& fleet,
                                           bool& outAnyStockAvailable,
                                           bool verboseReport);

    // Generates a PickingPlan for one candidate robot using the documented
    // nearest-reachable-rack heuristic. Returns nullptr if infeasible.
    static PickingPlan* generatePlanForRobot(const Order* order, const Robot* robot,
                                             const WarehouseGraph& graph,
                                             const ProductAVLTree& inventory,
                                             bool allowPartialShortage,
                                             string& outFailureReason);

    // Selects the best feasible robot for an order using the Robot Selection Rule:
    // 1) Fewest trips, 2) Smallest total travel distance, 3) Smallest RobotID.
    static PickingPlan* selectBestPlanForOrder(const Order* order, const WarehouseGraph& graph,
                                               const ProductAVLTree& inventory,
                                               const RobotFleet& fleet,
                                               bool allowPartialShortage,
                                               string& outDiagnostic);

    // Reserves inventory all-or-nothing and assigns the plan to the order and robot
    static bool commitPlanAssignment(Order* order, PickingPlan* plan,
                                     ProductAVLTree& inventory, RobotFleet& fleet,
                                     OrderManager& orderMgr);

    // Module 5 interactive workflow: inspects FCFS pending queue, handles shortages,
    // builds best picking plan, confirms, reserves & assigns, then offers execution menu.
    static void runOrderAssignmentMenu(WarehouseGraph& graph, ProductAVLTree& inventory,
                                       RobotFleet& fleet, OrderManager& orderMgr);

    // Module 6 operations
    static bool executeNextTrip(Order* order, const WarehouseGraph& graph,
                                ProductAVLTree& inventory, RobotFleet& fleet);
    static bool recalculateRoutes(Order* order, const WarehouseGraph& graph,
                                  const RobotFleet& fleet);
    static bool cancelAssignment(Order* order, ProductAVLTree& inventory,
                                 RobotFleet& fleet, OrderManager& orderMgr);

    // Module 6 interactive execution menu for an assigned order
    static void runExecutionSubMenu(Order* order, const WarehouseGraph& graph,
                                    ProductAVLTree& inventory, RobotFleet& fleet,
                                    OrderManager& orderMgr);
};

#endif // PICKING_PLANNER_H
