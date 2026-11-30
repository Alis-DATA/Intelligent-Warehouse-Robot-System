#include "ChargingManager.h"
#include "WarehouseGraph.h"
#include "RobotFleet.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <climits>

using namespace std;

// ChargingWaitQueue is a FIFO linked-list queue for robots waiting for a charger slot.

ChargingWaitQueue::ChargingWaitQueue() : frontPtr(nullptr), rearPtr(nullptr), count(0) {}

ChargingWaitQueue::~ChargingWaitQueue() {
    clear();
}

void ChargingWaitQueue::clear() {
    while (frontPtr != nullptr) {
        ChargingQueueNode* next = frontPtr->next;
        delete frontPtr;
        frontPtr = next;
    }
    rearPtr = nullptr;
    count = 0;
}

bool ChargingWaitQueue::isEmpty() const {
    return frontPtr == nullptr;
}

int ChargingWaitQueue::getSize() const {
    return count;
}

bool ChargingWaitQueue::contains(const string& robotId) const {
    ChargingQueueNode* curr = frontPtr;
    while (curr != nullptr) {
        if (curr->robotId == robotId) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

void ChargingWaitQueue::enqueue(const string& robotId) {
    if (contains(robotId)) {
        return;
    }
    ChargingQueueNode* node = new ChargingQueueNode(robotId);
    if (rearPtr == nullptr) {
        frontPtr = rearPtr = node;
    } else {
        rearPtr->next = node;
        rearPtr = node;
    }
    ++count;
}

string ChargingWaitQueue::dequeue() {
    if (frontPtr == nullptr) {
        return "";
    }
    ChargingQueueNode* popped = frontPtr;
    string rid = popped->robotId;
    frontPtr = frontPtr->next;
    if (frontPtr == nullptr) {
        rearPtr = nullptr;
    }
    delete popped;
    --count;
    return rid;
}

bool ChargingWaitQueue::remove(const string& robotId) {
    ChargingQueueNode* curr = frontPtr;
    ChargingQueueNode* prev = nullptr;
    while (curr != nullptr) {
        if (curr->robotId == robotId) {
            if (prev == nullptr) {
                frontPtr = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == rearPtr) {
                rearPtr = prev;
            }
            delete curr;
            --count;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

void ChargingWaitQueue::display() const {
    if (frontPtr == nullptr) {
        cout << "Empty";
        return;
    }
    cout << "Front -> ";
    ChargingQueueNode* curr = frontPtr;
    while (curr != nullptr) {
        cout << curr->robotId << " -> ";
        curr = curr->next;
    }
    cout << "NULL";
}

// ChargingStation stores active charging slots and its waiting queue.

ChargingStation::ChargingStation(const string& sid, const string& locId, int numSlots)
    : stationId(sid), locationId(locId), totalSlots(numSlots), next(nullptr) {
    for (int i = 0; i < MAX_CHARGING_SLOTS; ++i) {
        slots[i] = "";
    }
}

int ChargingStation::getFreeSlotCount() const {
    int freeCount = 0;
    for (int i = 0; i < totalSlots; ++i) {
        if (slots[i].empty()) {
            ++freeCount;
        }
    }
    return freeCount;
}

int ChargingStation::findFreeSlotIndex() const {
    for (int i = 0; i < totalSlots; ++i) {
        if (slots[i].empty()) {
            return i;
        }
    }
    return -1;
}

int ChargingStation::findRobotSlotIndex(const string& robotId) const {
    for (int i = 0; i < totalSlots; ++i) {
        if (slots[i] == robotId) {
            return i;
        }
    }
    return -1;
}

// ChargingManager handles charger allocation, completion, and queue promotion.

ChargingManager::ChargingManager() : stationsHead(nullptr), stationCount(0) {}

ChargingManager::~ChargingManager() {
    clear();
}

void ChargingManager::clear() {
    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        ChargingStation* next = curr->next;
        delete curr;
        curr = next;
    }
    stationsHead = nullptr;
    stationCount = 0;
}

ChargingStation* ChargingManager::findStation(const string& stationId) const {
    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        if (curr->stationId == stationId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

int ChargingManager::getStationCount() const {
    return stationCount;
}

bool ChargingManager::addStation(const string& stationId, const string& locId,
                                 int totalSlots, const WarehouseGraph& graph) {
    if (!Utils::isValidChargerId(stationId)) {
        cout << "Error: Invalid Charging Station ID '" << stationId << "' (expected C + digits).\n";
        return false;
    }
    if (findStation(stationId) != nullptr) {
        cout << "Error: Charging station '" << stationId << "' already exists.\n";
        return false;
    }
    LocationNode* loc = graph.findLocation(locId);
    if (loc == nullptr || loc->type != LOC_CHARGING) {
        cout << "Error: Charging station '" << stationId
                  << "' must be at an existing CHARGING location (got '" << locId << "').\n";
        return false;
    }
    if (totalSlots <= 0 || totalSlots > MAX_CHARGING_SLOTS) {
        cout << "Error: Station slot count must be between 1 and " << MAX_CHARGING_SLOTS << ".\n";
        return false;
    }

    ChargingStation* st = new ChargingStation(stationId, locId, totalSlots);
    if (stationsHead == nullptr) {
        stationsHead = st;
    } else {
        ChargingStation* tail = stationsHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = st;
    }
    ++stationCount;
    return true;
}

bool ChargingManager::loadChargersFromFile(const string& filepath, const WarehouseGraph& graph) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open chargers file '" << filepath << "'.\n";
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
            cout << "Warning: Skipping malformed charger line: " << trimmed << "\n";
            continue;
        }
        int slots = 0;
        if (!Utils::tryParseInt(parts[2], slots)) {
            cout << "Warning: Invalid slot count in charger line: " << trimmed << "\n";
            continue;
        }
        if (addStation(parts[0], parts[1], slots, graph)) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " charging stations from " << filepath << ".\n";
    return true;
}

ChargingStation* ChargingManager::findBestStationForRobot(const Robot* robot, const WarehouseGraph& graph,
                                                          bool requireFreeSlot, int& outDistance) const {
    outDistance = -1;
    if (robot == nullptr) {
        return nullptr;
    }

    ChargingStation* best = nullptr;
    int bestDist = INT_MAX;

    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        if (!requireFreeSlot || curr->getFreeSlotCount() > 0) {
            RouteResult route = graph.findShortestRouteDijkstra(robot->getCurrentLocation(), curr->locationId);
            if (route.reachable) {
                double travelCost = robot->calculateLegBatteryConsumption(route.totalDistance, 0.0);
                if (robot->getBatteryLevel() + 1e-9 >= travelCost) {
                    if (best == nullptr ||
                        route.totalDistance < bestDist ||
                        (route.totalDistance == bestDist && curr->stationId < best->stationId)) {
                        best = curr;
                        bestDist = route.totalDistance;
                    }
                }
            }
        }
        curr = curr->next;
    }

    if (best != nullptr) {
        outDistance = bestDist;
    }
    return best;
}

void ChargingManager::promoteNextQueuedRobot(ChargingStation* station, const WarehouseGraph& graph,
                                             RobotFleet& fleet) {
    if (station == nullptr) {
        return;
    }
    while (!station->waitQueue.isEmpty()) {
        int slotIdx = station->findFreeSlotIndex();
        if (slotIdx == -1) {
            return;
        }
        string nextRobotId = station->waitQueue.dequeue();
        Robot* nextRobot = fleet.findRobot(nextRobotId);
        if (nextRobot == nullptr || nextRobot->getStatus() != ROBOT_WAITING_CHARGING) {
            continue;
        }

        RouteResult route = graph.findShortestRouteDijkstra(nextRobot->getCurrentLocation(), station->locationId);
        double travelCost = route.reachable
                                ? nextRobot->calculateLegBatteryConsumption(route.totalDistance, 0.0)
                                : 1e9;
        if (!route.reachable || nextRobot->getBatteryLevel() + 1e-9 < travelCost) {
            nextRobot->setStatus(ROBOT_UNAVAILABLE);
            cout << "Warning: Queued robot '" << nextRobotId
                      << "' can no longer reach station " << station->stationId
                      << " and has been marked Unavailable.\n";
            continue;
        }

        double remainingBattery = nextRobot->getBatteryLevel() - travelCost;
        if (remainingBattery < 0.0) {
            remainingBattery = 0.0;
        }
        nextRobot->setBatteryLevel(remainingBattery);
        nextRobot->setCurrentLocation(station->locationId);
        nextRobot->setStatus(ROBOT_CHARGING);
        station->slots[slotIdx] = nextRobotId;
        cout << "Promoted queued robot '" << nextRobotId << "' into slot "
                  << (slotIdx + 1) << " at charging station " << station->stationId << ".\n";
        return;
    }
}

bool ChargingManager::sendRobotToCharge(const string& robotId, const WarehouseGraph& graph,
                                        RobotFleet& fleet) {
    Robot* robot = fleet.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    if (!robot->getAssignedTask().empty() || robot->getStatus() == ROBOT_ASSIGNED) {
        cout << "Error: Robot '" << robotId << "' has an active task and cannot be charged.\n";
        return false;
    }
    if (robot->getStatus() == ROBOT_CHARGING) {
        cout << "Robot '" << robotId << "' is already Charging.\n";
        return false;
    }
    if (robot->getStatus() == ROBOT_UNAVAILABLE) {
        cout << "Error: Robot '" << robotId << "' is Unavailable (maintenance/stranded).\n";
        return false;
    }
    ChargingStation* queuedStation = nullptr;
    if (robot->getStatus() == ROBOT_WAITING_CHARGING) {
        for (ChargingStation* curr = stationsHead; curr != nullptr; curr = curr->next) {
            if (curr->waitQueue.contains(robotId)) {
                queuedStation = curr;
                break;
            }
        }
    }

    // 1. Prefer nearest reachable station with a free slot
    int dist = -1;
    ChargingStation* freeStation = findBestStationForRobot(robot, graph, true, dist);
    if (freeStation != nullptr) {
        if (queuedStation != nullptr) {
            queuedStation->waitQueue.remove(robotId);
        }
        int slotIdx = freeStation->findFreeSlotIndex();
        double travelCost = robot->calculateLegBatteryConsumption(dist, 0.0);
        double remainingBattery = robot->getBatteryLevel() - travelCost;
        if (remainingBattery < 0.0) {
            remainingBattery = 0.0;
        }

        robot->setBatteryLevel(remainingBattery);
        robot->setCurrentLocation(freeStation->locationId);
        robot->setStatus(ROBOT_CHARGING);
        freeStation->slots[slotIdx] = robotId;

        cout << "Robot '" << robotId << "' moved to station " << freeStation->stationId
                  << " (" << freeStation->locationId << ", distance " << dist
                  << ") and started charging in slot " << (slotIdx + 1) << ".\n";
        return true;
    }

    if (queuedStation != nullptr) {
        cout << "Robot '" << robotId << "' is already waiting in the queue for station "
                  << queuedStation->stationId << ".\n";
        return false;
    }

    // 2. No free slot at any reachable station; try nearest reachable station to join queue
    ChargingStation* anyReachable = findBestStationForRobot(robot, graph, false, dist);
    if (anyReachable != nullptr) {
        anyReachable->waitQueue.enqueue(robotId);
        robot->setStatus(ROBOT_WAITING_CHARGING);
        cout << "All reachable charging slots are occupied. Robot '" << robotId
                  << "' joined the waiting queue for station " << anyReachable->stationId << ".\n";
        return true;
    }

    // 3. Cannot reach any charging station with current battery (or all pathways blocked)
    robot->setStatus(ROBOT_UNAVAILABLE);
    cout << "ALERT: Robot '" << robotId << "' cannot reach any charging station with its current battery ("
              << fixed << setprecision(1) << robot->getBatteryLevel()
              << "%). Status set to Unavailable for manual handling.\n";
    return false;
}

bool ChargingManager::completeChargingForRobot(const string& robotId, const WarehouseGraph& graph,
                                               RobotFleet& fleet) {
    Robot* robot = fleet.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }

    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        int slotIdx = curr->findRobotSlotIndex(robotId);
        if (slotIdx != -1) {
            curr->slots[slotIdx] = "";
            robot->setBatteryLevel(100.0);
            robot->setCurrentLocation(curr->locationId);
            robot->setStatus(ROBOT_AVAILABLE);

            cout << "Robot '" << robotId << "' finished charging at station " << curr->stationId
                      << ". Battery is now 100.0% and status is Available.\n";

            promoteNextQueuedRobot(curr, graph, fleet);
            return true;
        }
        curr = curr->next;
    }

    cout << "Error: Robot '" << robotId << "' is not currently charging at any station.\n";
    return false;
}

bool ChargingManager::removeRobotFromQueue(const string& robotId, RobotFleet& fleet) {
    Robot* robot = fleet.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }

    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        if (curr->waitQueue.remove(robotId)) {
            robot->setStatus(ROBOT_AVAILABLE);
            cout << "Removed robot '" << robotId << "' from waiting queue at station "
                      << curr->stationId << ". Status restored to Available.\n";
            return true;
        }
        curr = curr->next;
    }

    cout << "Error: Robot '" << robotId << "' was not found in any charging waiting queue.\n";
    return false;
}

void ChargingManager::findReachableStationInfo(const string& robotId, const WarehouseGraph& graph,
                                               const RobotFleet& fleet) const {
    Robot* robot = fleet.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return;
    }
    int distFree = -1;
    ChargingStation* freeSt = findBestStationForRobot(robot, graph, true, distFree);
    if (freeSt != nullptr) {
        cout << "Nearest reachable station with a free slot: " << freeSt->stationId
                  << " at " << freeSt->locationId << " (distance: " << distFree
                  << ", free slots: " << freeSt->getFreeSlotCount() << ").\n";
        return;
    }
    int distAny = -1;
    ChargingStation* anySt = findBestStationForRobot(robot, graph, false, distAny);
    if (anySt != nullptr) {
        cout << "No free slots, but nearest reachable station for queuing is: "
                  << anySt->stationId << " at " << anySt->locationId << " (distance: " << distAny << ").\n";
        return;
    }
    cout << "Robot '" << robotId << "' cannot reach any charging station.\n";
}

void ChargingManager::displayAllStations() const {
    if (stationsHead == nullptr) {
        cout << "No charging stations configured.\n";
        return;
    }
    cout << "\n--- Charging Stations (" << stationCount << ") ---\n";
    ChargingStation* curr = stationsHead;
    while (curr != nullptr) {
        cout << "Station " << curr->stationId << " (Location: " << curr->locationId << ") | "
                  << "Slots: " << curr->getFreeSlotCount() << "/" << curr->totalSlots << " free\n";
        cout << "  Active Slots : ";
        for (int i = 0; i < curr->totalSlots; ++i) {
            cout << "[" << (i + 1) << ": "
                      << (curr->slots[i].empty() ? "FREE" : curr->slots[i]) << "] ";
        }
        cout << "\n  Waiting Queue: ";
        curr->waitQueue.display();
        cout << "\n";
        curr = curr->next;
    }
}
