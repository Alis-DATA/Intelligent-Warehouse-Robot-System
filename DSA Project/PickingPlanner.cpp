#include "PickingPlanner.h"
#include "ProductInventory.h"
#include "RobotFleet.h"
#include "OrderManager.h"
#include "Utils.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <climits>

using namespace std;

// Trip and PickingPlan destructors and display helpers.

Trip::~Trip() {
    TripStop* curr = stopsHead;
    while (curr != nullptr) {
        TripStop* nextStop = curr->next;
        delete curr;
        curr = nextStop;
    }
    stopsHead = nullptr;
}

PickingPlan::PickingPlan(const string& oid, const string& rid)
    : orderId(oid), robotId(rid), tripsHead(nullptr), tripCount(0),
      totalDistance(0), totalEstimatedBattery(0.0), isPartialShortagePlan(false) {}

PickingPlan::~PickingPlan() {
    Trip* curr = tripsHead;
    while (curr != nullptr) {
        Trip* next = curr->next;
        delete curr;
        curr = next;
    }
    tripsHead = nullptr;
}

Trip* PickingPlan::getNextUnexecutedTrip() const {
    Trip* curr = tripsHead;
    while (curr != nullptr) {
        if (!curr->executed) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

bool PickingPlan::hasAnyCollectedStop() const {
    Trip* t = tripsHead;
    while (t != nullptr) {
        TripStop* s = t->stopsHead;
        while (s != nullptr) {
            if (s->collected) {
                return true;
            }
            s = s->next;
        }
        t = t->next;
    }
    return false;
}

void PickingPlan::displayPlan() const {
    cout << "\n--- PICKING PLAN ---\n";
    cout << "Order ID       : " << orderId << "\n";
    cout << "Assigned Robot : " << robotId << "\n";
    cout << "Total Trips    : " << tripCount << "\n";
    cout << "Total Distance : " << totalDistance << " units\n";
    cout << "Est. Battery   : " << fixed << setprecision(1)
              << totalEstimatedBattery << "%\n";
    if (isPartialShortagePlan) {
        cout << "Note           : Partial reservation plan (stock shortage).\n";
    }

    Trip* trip = tripsHead;
    while (trip != nullptr) {
        cout << "\nTrip " << trip->tripNumber
                  << (trip->executed ? " [EXECUTED]" : " [PENDING]") << ":\n";
        cout << "Start: " << trip->startLocationId << "\n";

        TripStop* stop = trip->stopsHead;
        string lastPrintedRack = "";
        while (stop != nullptr) {
            if (stop->rackId != lastPrintedRack) {
                cout << "\nVisit Rack " << stop->rackId
                          << " (Location " << stop->rackLocationId << ")\n";
                if (stop->approachRoute.reachable && stop->approachRoute.pathLength > 1) {
                    cout << "  Path: ";
                    for (int i = 0; i < stop->approachRoute.pathLength; ++i) {
                        cout << stop->approachRoute.pathIds[i];
                        if (i + 1 < stop->approachRoute.pathLength) {
                            cout << " -> ";
                        }
                    }
                    cout << " (" << stop->approachRoute.totalDistance << " units)\n";
                }
                lastPrintedRack = stop->rackId;
            }
            cout << "Collect " << stop->productId << ": " << stop->quantity << " units"
                      << (stop->collected ? " [Collected]" : "") << "\n";
            stop = stop->next;
        }

        cout << "\nDestination: Packing Station " << trip->packingStationId << "\n";
        if (trip->returnRoute.reachable && trip->returnRoute.pathLength > 0) {
            cout << "  Return Path: ";
            for (int i = 0; i < trip->returnRoute.pathLength; ++i) {
                cout << trip->returnRoute.pathIds[i];
                if (i + 1 < trip->returnRoute.pathLength) {
                    cout << " -> ";
                }
            }
            cout << " (" << trip->returnRoute.totalDistance << " units)\n";
        }
        cout << "Total Distance: " << trip->tripDistance << " units\n";
        cout << "Total Weight  : " << fixed << setprecision(1)
                  << trip->tripWeight << " kg\n";
        cout << "Estimated Battery Consumption: " << fixed << setprecision(1)
                  << trip->estimatedBattery << "%\n";
        trip = trip->next;
    }
    cout << "--------------------\n";
}

// Temporary linked list node used when sequencing allocated rack stops
struct PlannedAllocationItem {
    string rackId;
    string rackLocationId;
    string productId;
    int remainingQty;
    double unitWeight;
    PlannedAllocationItem* next;

    PlannedAllocationItem(const string& rk, const string& loc,
                          const string& pid, int qty, double wt)
        : rackId(rk), rackLocationId(loc), productId(pid),
          remainingQty(qty), unitWeight(wt), next(nullptr) {}
};

static void freePlannedItems(PlannedAllocationItem* head) {
    while (head != nullptr) {
        PlannedAllocationItem* next = head->next;
        delete head;
        head = next;
    }
}

// PickingPlanner route checking, plan generation, selection, and trip execution.

bool PickingPlanner::verifyRouteStillOpen(const RouteResult& route, const WarehouseGraph& graph) {
    if (!route.reachable || route.pathLength <= 0 || route.pathIds == nullptr) {
        return false;
    }
    for (int i = 0; i + 1 < route.pathLength; ++i) {
        if (!graph.isPathwayOpen(route.pathIds[i], route.pathIds[i + 1])) {
            return false;
        }
    }
    return true;
}

bool PickingPlanner::computeTripMetrics(Trip* trip, const Robot* robot, const WarehouseGraph& graph) {
    if (trip == nullptr || robot == nullptr) {
        return false;
    }
    string currLoc = trip->startLocationId;
    double carriedWeight = 0.0;
    trip->tripDistance = 0;
    trip->tripWeight = 0.0;
    trip->estimatedBattery = 0.0;

    TripStop* stop = trip->stopsHead;
    while (stop != nullptr) {
        stop->approachRoute = graph.findShortestRouteDijkstra(currLoc, stop->rackLocationId);
        if (!stop->approachRoute.reachable) {
            return false;
        }
        int legDist = stop->approachRoute.totalDistance;
        trip->tripDistance += legDist;
        trip->estimatedBattery += robot->calculateLegBatteryConsumption(legDist, carriedWeight);

        double stopWt = static_cast<double>(stop->quantity) * stop->unitWeight;
        carriedWeight += stopWt;
        trip->tripWeight += stopWt;
        currLoc = stop->rackLocationId;
        stop = stop->next;
    }

    trip->returnRoute = graph.findShortestRouteDijkstra(currLoc, trip->packingStationId);
    if (!trip->returnRoute.reachable) {
        return false;
    }
    int retDist = trip->returnRoute.totalDistance;
    trip->tripDistance += retDist;
    trip->estimatedBattery += robot->calculateLegBatteryConsumption(retDist, carriedWeight);
    return true;
}

bool PickingPlanner::checkOrderStockAvailability(const Order* order, const string& refLocId,
                                                 const WarehouseGraph& graph,
                                                 const ProductAVLTree& inventory,
                                                 bool& outAnyStockAvailable,
                                                 bool verboseReport) {
    outAnyStockAvailable = false;
    if (order == nullptr || order->itemsHead == nullptr) {
        return false;
    }

    bool allSatisfied = true;
    OrderItem* item = order->itemsHead;
    while (item != nullptr) {
        int needed = item->getRemainingQuantity();
        if (needed > 0) {
            RackAllocationNode* allocList = nullptr;
            int alloc = inventory.allocateRacksForProduct(item->productId, needed, refLocId, graph, allocList);
            ProductAVLTree::freeAllocationList(allocList);

            if (alloc > 0) {
                outAnyStockAvailable = true;
            }
            if (alloc < needed) {
                allSatisfied = false;
                if (verboseReport) {
                    ProductNode* prod = inventory.searchProduct(item->productId);
                    int totalAvail = (prod != nullptr) ? inventory.calculateAvailableStock(prod) : 0;
                    cout << "  - Stock shortage for " << item->productId
                              << ": needed " << needed
                              << ", reachable available = " << alloc
                              << " (total available across all racks = " << totalAvail << ").\n";
                }
            }
        }
        item = item->next;
    }
    return allSatisfied;
}

bool PickingPlanner::checkOrderStockAcrossFleet(const Order* order,
                                              const WarehouseGraph& graph,
                                              const ProductAVLTree& inventory,
                                              const RobotFleet& fleet,
                                              bool& outAnyStockAvailable,
                                              bool verboseReport) {
    outAnyStockAvailable = false;
    if (order == nullptr || order->itemsHead == nullptr) {
        return false;
    }

    string bestLoc = "";
    int bestTotalAlloc = -1;

    for (RobotListNode* rn = fleet.getHead(); rn != nullptr; rn = rn->next) {
        if (rn->robot->getStatus() != ROBOT_AVAILABLE) {
            continue;
        }
        const string& candLoc = rn->robot->getCurrentLocation();
        bool candAny = false;
        if (checkOrderStockAvailability(order, candLoc, graph, inventory, candAny, false)) {
            return checkOrderStockAvailability(order, candLoc, graph, inventory, outAnyStockAvailable, verboseReport);
        }

        int totalAlloc = 0;
        for (OrderItem* item = order->itemsHead; item != nullptr; item = item->next) {
            int needed = item->getRemainingQuantity();
            if (needed > 0) {
                RackAllocationNode* allocList = nullptr;
                totalAlloc += inventory.allocateRacksForProduct(item->productId, needed, candLoc, graph, allocList);
                ProductAVLTree::freeAllocationList(allocList);
            }
        }
        if (totalAlloc > bestTotalAlloc) {
            bestTotalAlloc = totalAlloc;
            bestLoc = candLoc;
        }
    }

    if (bestLoc.empty() && graph.getLocationsHead() != nullptr) {
        bestLoc = graph.getLocationsHead()->id;
    }

    return checkOrderStockAvailability(order, bestLoc, graph, inventory, outAnyStockAvailable, verboseReport);
}

PickingPlan* PickingPlanner::generatePlanForRobot(const Order* order, const Robot* robot,
                                                  const WarehouseGraph& graph,
                                                  const ProductAVLTree& inventory,
                                                  bool allowPartialShortage,
                                                  string& outFailureReason) {
    outFailureReason = "";
    if (order == nullptr || robot == nullptr) {
        outFailureReason = "Invalid order or robot.";
        return nullptr;
    }
    if (robot->getStatus() != ROBOT_AVAILABLE) {
        outFailureReason = "Robot is not Available.";
        return nullptr;
    }

    // Step 1: Allocate stock to racks using Module 2 rule from robot's current location
    PlannedAllocationItem* poolHead = nullptr;
    PlannedAllocationItem* poolTail = nullptr;
    double totalAllocatedWeight = 0.0;
    double maxAllocatedUnitWeight = 0.0;
    bool shortageOccurred = false;

    OrderItem* item = order->itemsHead;
    while (item != nullptr) {
        int needed = item->getRemainingQuantity();
        if (needed > 0) {
            ProductNode* prod = inventory.searchProduct(item->productId);
            if (prod == nullptr) {
                freePlannedItems(poolHead);
                outFailureReason = "Product '" + item->productId + "' not found in inventory.";
                return nullptr;
            }

            RackAllocationNode* allocList = nullptr;
            int allocated = inventory.allocateRacksForProduct(item->productId, needed,
                                                              robot->getCurrentLocation(),
                                                              graph, allocList);
            if (allocated < needed) {
                shortageOccurred = true;
                if (!allowPartialShortage) {
                    ProductAVLTree::freeAllocationList(allocList);
                    freePlannedItems(poolHead);
                    outFailureReason = "Stock shortage or unreachable stock for " + item->productId;
                    return nullptr;
                }
            }

            RackAllocationNode* node = allocList;
            while (node != nullptr) {
                if (node->quantity > 0) {
                    PlannedAllocationItem* pItem = new PlannedAllocationItem(
                        node->rackId, node->locationId, item->productId, node->quantity, prod->unitWeight);
                    if (poolHead == nullptr) {
                        poolHead = poolTail = pItem;
                    } else {
                        poolTail->next = pItem;
                        poolTail = pItem;
                    }
                    totalAllocatedWeight += static_cast<double>(node->quantity) * prod->unitWeight;
                    if (prod->unitWeight > maxAllocatedUnitWeight) {
                        maxAllocatedUnitWeight = prod->unitWeight;
                    }
                }
                node = node->next;
            }
            ProductAVLTree::freeAllocationList(allocList);
        }
        item = item->next;
    }

    if (poolHead == nullptr) {
        outFailureReason = "No allocatable items available for this order.";
        return nullptr;
    }

    // Check robot type eligibility and single-unit carrying capacity
    if (!robot->isEligibleForOrder(totalAllocatedWeight, maxAllocatedUnitWeight)) {
        freePlannedItems(poolHead);
        outFailureReason = "Robot type '" + robot->getTypeName() + "' is not eligible for this order.";
        return nullptr;
    }
    if (maxAllocatedUnitWeight > robot->getMaxCapacity() + 1e-9) {
        freePlannedItems(poolHead);
        outFailureReason = "Robot capacity is smaller than heaviest single unit (" +
                           to_string(maxAllocatedUnitWeight) + " kg).";
        return nullptr;
    }

    // Step 2: Build deterministic visit sequence using nearest-reachable-rack heuristic
    // First collect distinct racks from poolHead
    int itemCount = 0;
    for (PlannedAllocationItem* p = poolHead; p != nullptr; p = p->next) {
        ++itemCount;
    }

    PlannedAllocationItem** itemArr = new PlannedAllocationItem*[itemCount];
    bool* itemSequenced = new bool[itemCount];
    int idx = 0;
    for (PlannedAllocationItem* p = poolHead; p != nullptr; p = p->next) {
        itemArr[idx] = p;
        itemSequenced[idx] = false;
        ++idx;
    }

    // Sort itemArr deterministically by (rackId, productId) so items at the same rack are ordered consistently
    for (int i = 0; i < itemCount - 1; ++i) {
        for (int j = i + 1; j < itemCount; ++j) {
            if (itemArr[j]->rackId < itemArr[i]->rackId ||
                (itemArr[j]->rackId == itemArr[i]->rackId &&
                 itemArr[j]->productId < itemArr[i]->productId)) {
                PlannedAllocationItem* tmp = itemArr[i];
                itemArr[i] = itemArr[j];
                itemArr[j] = tmp;
            }
        }
    }

    PlannedAllocationItem** visitSeq = new PlannedAllocationItem*[itemCount];
    int seqCount = 0;
    string currLoc = robot->getCurrentLocation();

    while (seqCount < itemCount) {
        int bestIdx = -1;
        int bestDist = INT_MAX;
        for (int i = 0; i < itemCount; ++i) {
            if (!itemSequenced[i]) {
                RouteResult r = graph.findShortestRouteDijkstra(currLoc, itemArr[i]->rackLocationId);
                if (r.reachable) {
                    if (bestIdx == -1 ||
                        r.totalDistance < bestDist ||
                        (r.totalDistance == bestDist && itemArr[i]->rackId < itemArr[bestIdx]->rackId)) {
                        bestIdx = i;
                        bestDist = r.totalDistance;
                    }
                }
            }
        }

        if (bestIdx == -1) {
            delete[] visitSeq;
            delete[] itemSequenced;
            delete[] itemArr;
            freePlannedItems(poolHead);
            outFailureReason = "One or more allocated racks became unreachable.";
            return nullptr;
        }

        string chosenRack = itemArr[bestIdx]->rackId;
        currLoc = itemArr[bestIdx]->rackLocationId;
        for (int i = 0; i < itemCount; ++i) {
            if (!itemSequenced[i] && itemArr[i]->rackId == chosenRack) {
                itemSequenced[i] = true;
                visitSeq[seqCount++] = itemArr[i];
            }
        }
    }

    // Step 3 & 4: Build trips by splitting items at whole-unit capacity limits
    PickingPlan* plan = new PickingPlan(order->orderId, robot->getId());
    plan->isPartialShortagePlan = shortageOccurred;

    int tripNum = 1;
    Trip* currTrip = new Trip(tripNum, robot->getCurrentLocation());
    TripStop* currTripStopTail = nullptr;
    Trip* tripsTail = nullptr;

    double currTripWeight = 0.0;
    string prevLoc = robot->getCurrentLocation();

    for (int i = 0; i < seqCount; ++i) {
        PlannedAllocationItem* pItem = visitSeq[i];
        while (pItem->remainingQty > 0) {
            // Check if at least 1 more unit fits in current trip
            if (currTripWeight + pItem->unitWeight <= robot->getMaxCapacity() + 1e-9) {
                int fit = 0;
                while (fit < pItem->remainingQty &&
                       currTripWeight + static_cast<double>(fit + 1) * pItem->unitWeight <=
                           robot->getMaxCapacity() + 1e-9) {
                    ++fit;
                }
                TripStop* stop = new TripStop(pItem->rackId, pItem->rackLocationId,
                                              pItem->productId, fit, pItem->unitWeight);
                if (currTrip->stopsHead == nullptr) {
                    currTrip->stopsHead = currTripStopTail = stop;
                } else {
                    currTripStopTail->next = stop;
                    currTripStopTail = stop;
                }
                currTripWeight += static_cast<double>(fit) * pItem->unitWeight;
                pItem->remainingQty -= fit;
                prevLoc = pItem->rackLocationId;
            } else {
                // Current trip is full: route to nearest packing station, unload, start next trip
                RouteResult dummyRoute;
                string packingLoc = graph.findNearestPackingStation(prevLoc, dummyRoute);
                if (packingLoc.empty()) {
                    delete currTrip;
                    delete plan;
                    delete[] visitSeq;
                    delete[] itemSequenced;
                    delete[] itemArr;
                    freePlannedItems(poolHead);
                    outFailureReason = "No packing station reachable from rack " + prevLoc + ".";
                    return nullptr;
                }
                currTrip->packingStationId = packingLoc;
                if (!computeTripMetrics(currTrip, robot, graph)) {
                    delete currTrip;
                    delete plan;
                    delete[] visitSeq;
                    delete[] itemSequenced;
                    delete[] itemArr;
                    freePlannedItems(poolHead);
                    outFailureReason = "Failed to compute route metrics for trip.";
                    return nullptr;
                }

                if (plan->tripsHead == nullptr) {
                    plan->tripsHead = tripsTail = currTrip;
                } else {
                    tripsTail->next = currTrip;
                    tripsTail = currTrip;
                }
                plan->tripCount++;
                plan->totalDistance += currTrip->tripDistance;
                plan->totalEstimatedBattery += currTrip->estimatedBattery;

                ++tripNum;
                currTrip = new Trip(tripNum, packingLoc);
                currTripStopTail = nullptr;
                currTripWeight = 0.0;
                prevLoc = packingLoc;
            }
        }
    }

    // Close the final trip to the nearest packing station
    RouteResult finalDummyRoute;
    string finalPackingLoc = graph.findNearestPackingStation(prevLoc, finalDummyRoute);
    if (finalPackingLoc.empty()) {
        delete currTrip;
        delete plan;
        delete[] visitSeq;
        delete[] itemSequenced;
        delete[] itemArr;
        freePlannedItems(poolHead);
        outFailureReason = "No packing station reachable from final rack " + prevLoc + ".";
        return nullptr;
    }
    currTrip->packingStationId = finalPackingLoc;
    if (!computeTripMetrics(currTrip, robot, graph)) {
        delete currTrip;
        delete plan;
        delete[] visitSeq;
        delete[] itemSequenced;
        delete[] itemArr;
        freePlannedItems(poolHead);
        outFailureReason = "Failed to compute route metrics for final trip.";
        return nullptr;
    }

    if (plan->tripsHead == nullptr) {
        plan->tripsHead = tripsTail = currTrip;
    } else {
        tripsTail->next = currTrip;
        tripsTail = currTrip;
    }
    plan->tripCount++;
    plan->totalDistance += currTrip->tripDistance;
    plan->totalEstimatedBattery += currTrip->estimatedBattery;

    delete[] visitSeq;
    delete[] itemSequenced;
    delete[] itemArr;
    freePlannedItems(poolHead);

    // Step 5: Check 10% safety reserve requirement
    if (robot->getBatteryLevel() + 1e-9 < plan->totalEstimatedBattery + 10.0) {
        ostringstream oss;
        oss << "Insufficient battery (" << fixed << setprecision(1)
            << robot->getBatteryLevel() << "% < required "
            << (plan->totalEstimatedBattery + 10.0) << "% including 10% reserve).";
        outFailureReason = oss.str();
        delete plan;
        return nullptr;
    }

    return plan;
}

PickingPlan* PickingPlanner::selectBestPlanForOrder(const Order* order, const WarehouseGraph& graph,
                                                    const ProductAVLTree& inventory,
                                                    const RobotFleet& fleet,
                                                    bool allowPartialShortage,
                                                    string& outDiagnostic) {
    PickingPlan* bestPlan = nullptr;
    int availableRobots = 0;
    int batteryRejections = 0;
    int eligibilityRejections = 0;
    int capacityRejections = 0;
    int routeOrStockRejections = 0;

    RobotListNode* curr = fleet.getHead();
    while (curr != nullptr) {
        Robot* robot = curr->robot;
        if (robot->getStatus() == ROBOT_AVAILABLE) {
            ++availableRobots;
            string failReason;
            PickingPlan* cand = generatePlanForRobot(order, robot, graph, inventory,
                                                     allowPartialShortage, failReason);
            if (cand != nullptr) {
                bool better = false;
                if (bestPlan == nullptr) {
                    better = true;
                } else if (cand->tripCount < bestPlan->tripCount) {
                    better = true;
                } else if (cand->tripCount == bestPlan->tripCount &&
                           cand->totalDistance < bestPlan->totalDistance) {
                    better = true;
                } else if (cand->tripCount == bestPlan->tripCount &&
                           cand->totalDistance == bestPlan->totalDistance &&
                           cand->robotId < bestPlan->robotId) {
                    better = true;
                }

                if (better) {
                    delete bestPlan;
                    bestPlan = cand;
                } else {
                    delete cand;
                }
            } else {
                if (failReason.find("battery") != string::npos) {
                    ++batteryRejections;
                } else if (failReason.find("eligible") != string::npos) {
                    ++eligibilityRejections;
                } else if (failReason.find("capacity") != string::npos) {
                    ++capacityRejections;
                } else {
                    ++routeOrStockRejections;
                }
            }
        }
        curr = curr->next;
    }

    if (bestPlan == nullptr) {
        if (availableRobots == 0) {
            outDiagnostic = "No Available robots in the fleet.";
        } else if (batteryRejections > 0 && batteryRejections == availableRobots - eligibilityRejections - capacityRejections) {
            outDiagnostic = "Eligible robot(s) lack sufficient battery (need estimated consumption + 10% reserve). Suggest sending robots to charging!";
        } else {
            ostringstream oss;
            oss << "No feasible robot found among " << availableRobots << " available robot(s) "
                << "(Eligibility fails: " << eligibilityRejections
                << ", Capacity fails: " << capacityRejections
                << ", Battery fails: " << batteryRejections
                << ", Route/Stock fails: " << routeOrStockRejections << ").";
            if (batteryRejections > 0) {
                oss << " Suggest charging low-battery robots.";
            }
            outDiagnostic = oss.str();
        }
    } else {
        outDiagnostic = "Plan generated successfully.";
    }

    return bestPlan;
}

bool PickingPlanner::commitPlanAssignment(Order* order, PickingPlan* plan,
                                          ProductAVLTree& inventory, RobotFleet& fleet,
                                          OrderManager& orderMgr) {
    if (order == nullptr || plan == nullptr) {
        return false;
    }

    // All-or-nothing check before reserving any rack entry
    // Aggregate needed reservations per (productId, rackId) across all trips
    struct ResReq {
        string pid;
        string rk;
        int qty;
        ResReq* next;
        ResReq(const string& p, const string& r, int q)
            : pid(p), rk(r), qty(q), next(nullptr) {}
    };

    ResReq* reqHead = nullptr;
    for (Trip* t = plan->tripsHead; t != nullptr; t = t->next) {
        for (TripStop* s = t->stopsHead; s != nullptr; s = s->next) {
            ResReq* existing = reqHead;
            while (existing != nullptr) {
                if (existing->pid == s->productId && existing->rk == s->rackId) {
                    existing->qty += s->quantity;
                    break;
                }
                existing = existing->next;
            }
            if (existing == nullptr) {
                ResReq* node = new ResReq(s->productId, s->rackId, s->quantity);
                node->next = reqHead;
                reqHead = node;
            }
        }
    }

    // Phase 1: verify all rack entries still have sufficient available stock
    bool allAvailable = true;
    for (ResReq* r = reqHead; r != nullptr; r = r->next) {
        ProductNode* prod = inventory.searchProduct(r->pid);
        RackEntry* entry = inventory.findRackEntry(prod, r->rk);
        if (entry == nullptr || entry->getAvailableQuantity() < r->qty) {
            allAvailable = false;
            break;
        }
    }

    if (!allAvailable) {
        while (reqHead != nullptr) {
            ResReq* nx = reqHead->next;
            delete reqHead;
            reqHead = nx;
        }
        cout << "Error: All-or-nothing reservation failed due to insufficient available stock.\n";
        return false;
    }

    // Phase 2: apply all reservations
    for (ResReq* r = reqHead; r != nullptr; r = r->next) {
        inventory.addReservation(r->pid, r->rk, order->orderId, r->qty);
    }
    while (reqHead != nullptr) {
        ResReq* nx = reqHead->next;
        delete reqHead;
        reqHead = nx;
    }

    // Phase 3: update order & robot status and remove from pending queue
    orderMgr.updateOrderStatus(order, ORDER_RESERVED);
    delete order->activePlan;
    order->activePlan = plan;
    if (!fleet.assignRobotToTask(plan->robotId, order->orderId)) {
        // Rollback if robot assignment failed unexpectedly
        inventory.releaseAllReservationsForOrder(order->orderId);
        order->activePlan = nullptr;
        order->status = ORDER_PENDING;
        orderMgr.getPendingQueue().enqueueFront(order);
        return false;
    }
    orderMgr.updateOrderStatus(order, ORDER_ASSIGNED);
    return true;
}

void PickingPlanner::runOrderAssignmentMenu(WarehouseGraph& graph, ProductAVLTree& inventory,
                                            RobotFleet& fleet, OrderManager& orderMgr) {
    orderMgr.removeCancelledFromQueue();
    if (orderMgr.getPendingQueue().isEmpty()) {
        cout << "Pending order queue is empty. No orders to process.\n";
        return;
    }

    OrderQueueNode* qNode = orderMgr.getPendingQueue().getFrontNode();
    while (qNode != nullptr) {
        Order* ord = qNode->order;
        OrderQueueNode* nextNode = qNode->next;

        cout << "\nChecking Pending Order: " << ord->orderId
                  << " (Customer: " << ord->customerId << ")\n";

        bool anyStock = false;
        bool fullStock = checkOrderStockAcrossFleet(ord, graph, inventory, fleet, anyStock, true);
        bool allowPartial = false;

        if (!fullStock) {
            cout << "Order '" << ord->orderId << "' cannot be fully reserved.\n";
            if (!anyStock) {
                cout << "No reachable stock is available for this order. Keeping it in queue and trying next order...\n";
                qNode = nextNode;
                continue;
            }
            if (Utils::readYesNo("Reserve only the available quantity for '" + ord->orderId + "'?")) {
                allowPartial = true;
            } else {
                cout << "Leaving '" << ord->orderId << "' Pending in queue and checking next order...\n";
                qNode = nextNode;
                continue;
            }
        }

        string diagnostic;
        PickingPlan* plan = selectBestPlanForOrder(ord, graph, inventory, fleet, allowPartial, diagnostic);
        if (plan == nullptr) {
            cout << "Cannot assign order '" << ord->orderId << "': " << diagnostic << "\n";
            if (nextNode != nullptr && Utils::readYesNo("Keep '" + ord->orderId + "' in queue and try next pending order?")) {
                qNode = nextNode;
                continue;
            }
            return;
        }

        plan->displayPlan();
        if (Utils::readYesNo("Confirm this picking plan and reserve inventory?")) {
            if (commitPlanAssignment(ord, plan, inventory, fleet, orderMgr)) {
                cout << "Order '" << ord->orderId << "' reserved and assigned to robot '"
                          << plan->robotId << "'.\n";
                runExecutionSubMenu(ord, graph, inventory, fleet, orderMgr);
            } else {
                delete plan;
            }
        } else {
            delete plan;
            cout << "Plan cancelled. Order '" << ord->orderId << "' remains Pending in queue.\n";
        }
        return;
    }

    cout << "Reached end of pending queue; no eligible order was assigned.\n";
}

bool PickingPlanner::executeNextTrip(Order* order, const WarehouseGraph& graph,
                                     ProductAVLTree& inventory, RobotFleet& fleet) {
    if (order == nullptr || order->activePlan == nullptr) {
        cout << "Error: Order does not have an active picking plan.\n";
        return false;
    }
    PickingPlan* plan = order->activePlan;
    Trip* trip = plan->getNextUnexecutedTrip();
    if (trip == nullptr) {
        cout << "All trips in this picking plan have already been executed.\n";
        return false;
    }
    Robot* robot = fleet.findRobot(plan->robotId);
    if (robot == nullptr) {
        cout << "Error: Assigned robot '" << plan->robotId << "' not found.\n";
        return false;
    }

    // 1. Validate routes (every pathway on planned routes must still be OPEN)
    for (TripStop* stop = trip->stopsHead; stop != nullptr; stop = stop->next) {
        if (!verifyRouteStillOpen(stop->approachRoute, graph)) {
            cout << "Validation FAILED: Pathway along route to rack " << stop->rackId
                      << " (" << stop->rackLocationId << ") is blocked or removed.\n"
                      << "Please select 'Recalculate Route' before executing.\n";
            return false;
        }
    }
    if (!verifyRouteStillOpen(trip->returnRoute, graph)) {
        cout << "Validation FAILED: Pathway along return route to packing station "
                  << trip->packingStationId << " is blocked or removed.\n"
                  << "Please select 'Recalculate Route' before executing.\n";
        return false;
    }

    // 2. Validate battery (estimated consumption + 10% safety reserve)
    if (robot->getBatteryLevel() + 1e-9 < trip->estimatedBattery + 10.0) {
        cout << "Validation FAILED: Robot '" << robot->getId() << "' battery ("
                  << fixed << setprecision(1) << robot->getBatteryLevel()
                  << "%) is below trip requirement + 10% safety reserve ("
                  << (trip->estimatedBattery + 10.0) << "%).\n";
        return false;
    }

    // 3. Validate carrying capacity
    if (trip->tripWeight > robot->getMaxCapacity() + 1e-9) {
        cout << "Validation FAILED: Trip weight (" << trip->tripWeight
                  << " kg) exceeds robot capacity (" << robot->getMaxCapacity() << " kg).\n";
        return false;
    }

    // 4. Validate stock, reservations, and no double deduction
    for (TripStop* stop = trip->stopsHead; stop != nullptr; stop = stop->next) {
        if (stop->collected) {
            cout << "Validation FAILED: Stop at rack " << stop->rackId
                      << " for " << stop->productId << " was already collected.\n";
            return false;
        }
        ProductNode* prod = inventory.searchProduct(stop->productId);
        RackEntry* rack = inventory.findRackEntry(prod, stop->rackId);
        if (rack == nullptr ||
            rack->totalQuantity < stop->quantity ||
            rack->reservedQuantity < stop->quantity ||
            inventory.getOrderReservationOnRack(rack, order->orderId) < stop->quantity) {
            cout << "Validation FAILED: Reservation or stock mismatch at rack "
                      << stop->rackId << " for product " << stop->productId << ".\n";
            return false;
        }
    }

    // --- All validations passed: apply state updates ---
    for (TripStop* stop = trip->stopsHead; stop != nullptr; stop = stop->next) {
        stop->collected = true;
        inventory.consumeReservation(stop->productId, stop->rackId, order->orderId, stop->quantity);

        OrderItem* item = order->itemsHead;
        while (item != nullptr) {
            if (item->productId == stop->productId) {
                item->deliveredQuantity += stop->quantity;
                break;
            }
            item = item->next;
        }
    }

    trip->executed = true;
    robot->setCurrentLocation(trip->packingStationId);
    double newBattery = robot->getBatteryLevel() - trip->estimatedBattery;
    if (newBattery < 0.0) {
        newBattery = 0.0;
    }
    robot->setBatteryLevel(newBattery);

    cout << "Trip " << trip->tripNumber << " executed successfully!\n"
              << "Robot '" << robot->getId() << "' delivered " << fixed << setprecision(1)
              << trip->tripWeight << " kg to Packing Station " << trip->packingStationId
              << " (Remaining battery: " << robot->getBatteryLevel() << "%).\n";

    // Check if this was the final trip in the plan
    if (plan->getNextUnexecutedTrip() == nullptr) {
        fleet.releaseRobot(robot->getId());
        if (order->allItemsDelivered()) {
            order->status = ORDER_COMPLETED;
            cout << "Order '" << order->orderId << "' is now COMPLETED.\n";
        } else {
            order->status = ORDER_PARTIALLY_FULFILLED;
            cout << "Order '" << order->orderId << "' is now PARTIALLY FULFILLED.\n";
        }
    } else {
        order->status = ORDER_PARTIALLY_FULFILLED;
        cout << "Order '" << order->orderId << "' is now PARTIALLY FULFILLED (more trips remain).\n";
    }

    return true;
}

bool PickingPlanner::recalculateRoutes(Order* order, const WarehouseGraph& graph,
                                       const RobotFleet& fleet) {
    if (order == nullptr || order->activePlan == nullptr) {
        cout << "Error: No active plan to recalculate.\n";
        return false;
    }
    if (order->status == ORDER_COMPLETED ||
        order->activePlan->getNextUnexecutedTrip() == nullptr) {
        cout << "Error: Completed order '" << order->orderId
             << "' has no remaining trips to recalculate.\n";
        return false;
    }
    PickingPlan* plan = order->activePlan;
    Robot* robot = fleet.findRobot(plan->robotId);
    if (robot == nullptr) {
        cout << "Error: Assigned robot not found.\n";
        return false;
    }

    int newTotalDist = 0;
    double newTotalBattery = 0.0;
    string expectedStart = robot->getCurrentLocation();

    Trip* trip = plan->tripsHead;
    while (trip != nullptr) {
        if (trip->executed) {
            newTotalDist += trip->tripDistance;
            newTotalBattery += trip->estimatedBattery;
            expectedStart = trip->packingStationId;
        } else {
            trip->startLocationId = expectedStart;
            if (!computeTripMetrics(trip, robot, graph)) {
                cout << "Recalculation FAILED: A planned rack or packing station on Trip "
                          << trip->tripNumber << " is now unreachable!\n"
                          << "You should cancel this assignment so the order can be re-planned.\n";
                return false;
            }
            newTotalDist += trip->tripDistance;
            newTotalBattery += trip->estimatedBattery;
            expectedStart = trip->packingStationId;
        }
        trip = trip->next;
    }

    plan->totalDistance = newTotalDist;
    plan->totalEstimatedBattery = newTotalBattery;
    cout << "Routes recalculated successfully (Total Distance: " << plan->totalDistance
              << " units, Est. Battery: " << fixed << setprecision(1)
              << plan->totalEstimatedBattery << "%).\n";
    return true;
}

bool PickingPlanner::cancelAssignment(Order* order, ProductAVLTree& inventory,
                                      RobotFleet& fleet, OrderManager& orderMgr) {
    if (order == nullptr || order->activePlan == nullptr) {
        cout << "Error: Order does not have an active assignment.\n";
        return false;
    }
    if (order->status == ORDER_COMPLETED ||
        order->activePlan->getNextUnexecutedTrip() == nullptr) {
        cout << "Error: Completed order '" << order->orderId
             << "' cannot have its assignment cancelled.\n";
        return false;
    }
    string robotId = order->activePlan->robotId;
    // Release any remaining uncollected reservations
    inventory.releaseAllReservationsForOrder(order->orderId);
    fleet.releaseRobot(robotId);

    delete order->activePlan;
    order->activePlan = nullptr;

    order->status = ORDER_PENDING;
    orderMgr.getPendingQueue().enqueueFront(order);
    cout << "Assignment cancelled for order '" << order->orderId
              << "'. Uncollected reservations released, robot '" << robotId
              << "' freed, and order returned to the FRONT of the pending queue.\n";
    return true;
}

void PickingPlanner::runExecutionSubMenu(Order* order, const WarehouseGraph& graph,
                                         ProductAVLTree& inventory, RobotFleet& fleet,
                                         OrderManager& orderMgr) {
    if (order == nullptr || order->activePlan == nullptr) {
        cout << "No active picking plan for this order.\n";
        return;
    }

    while (true) {
        Trip* nextTrip = order->activePlan->getNextUnexecutedTrip();
        if (nextTrip == nullptr) {
            cout << "All planned trips for order '" << order->orderId << "' are complete.\n";
            return;
        }

        cout << "\n--- EXECUTE PICKING TASK ---\n";
        cout << "Order ID: " << order->orderId << "\n";
        cout << "Assigned Robot: " << order->activePlan->robotId << "\n";
        cout << "\nTrip " << nextTrip->tripNumber << ":\n";
        cout << "Start: " << nextTrip->startLocationId << "\n";
        TripStop* s = nextTrip->stopsHead;
        string lastRack = "";
        while (s != nullptr) {
            if (s->rackId != lastRack) {
                cout << "\nVisit Rack " << s->rackId << "\n";
                lastRack = s->rackId;
            }
            cout << "Collect " << s->productId << ": " << s->quantity << " units\n";
            s = s->next;
        }
        cout << "\nDestination: Packing Station " << nextTrip->packingStationId << "\n";
        cout << "\nTotal Distance: " << nextTrip->tripDistance << " units\n";
        cout << "Total Weight: " << fixed << setprecision(1) << nextTrip->tripWeight << " kg\n";
        cout << "Estimated Battery Consumption: " << fixed << setprecision(1)
                  << nextTrip->estimatedBattery << "%\n\n";
        cout << "1. Execute Trip\n";
        cout << "2. Recalculate Route\n";
        cout << "3. Cancel Assignment\n";
        cout << "4. Assign but not execute now (Return to Menu)\n";

        int choice = Utils::readIntInRange("Select option (1-4): ", 1, 4);
        if (choice == 1) {
            executeNextTrip(order, graph, inventory, fleet);
        } else if (choice == 2) {
            if (!recalculateRoutes(order, graph, fleet)) {
                if (Utils::readYesNo("Would you like to Cancel Assignment now?")) {
                    cancelAssignment(order, inventory, fleet, orderMgr);
                    return;
                }
            }
        } else if (choice == 3) {
            cancelAssignment(order, inventory, fleet, orderMgr);
            return;
        } else {
            return;
        }
    }
}
