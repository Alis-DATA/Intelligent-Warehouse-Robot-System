#ifndef CHARGING_MANAGER_H
#define CHARGING_MANAGER_H

#include <string>

using namespace std;

class WarehouseGraph;
class RobotFleet;
class Robot;

// Module 7: Charging station slot arrays and per-station FIFO waiting queues.

const int MAX_CHARGING_SLOTS = 10;

// Linked list node representing one robot waiting in a station FIFO queue
struct ChargingQueueNode {
    string robotId;
    ChargingQueueNode* next;

    ChargingQueueNode(const string& rid) : robotId(rid), next(nullptr) {}
};

// Manual FIFO queue for robots waiting at a charging station
class ChargingWaitQueue {
private:
    ChargingQueueNode* frontPtr;
    ChargingQueueNode* rearPtr;
    int count;

public:
    ChargingWaitQueue();
    ~ChargingWaitQueue();

    ChargingWaitQueue(const ChargingWaitQueue&) = delete;
    ChargingWaitQueue& operator=(const ChargingWaitQueue&) = delete;

    bool isEmpty() const;
    int getSize() const;
    const ChargingQueueNode* getFrontNode() const { return frontPtr; }
    bool contains(const string& robotId) const;
    void enqueue(const string& robotId);
    string dequeue();
    bool remove(const string& robotId);
    void display() const;
    void clear();
};

// Represents a physical charging bay with fixed slots and a FIFO waiting queue
struct ChargingStation {
    string stationId;
    string locationId;
    int totalSlots;
    string slots[MAX_CHARGING_SLOTS]; // Empty string = free slot
    ChargingWaitQueue waitQueue;
    ChargingStation* next;

    ChargingStation(const string& sid, const string& locId, int numSlots);

    int getFreeSlotCount() const;
    int findFreeSlotIndex() const;
    int findRobotSlotIndex(const string& robotId) const;
};

// Manages all charging stations, slot assignments, and FIFO queue promotion
class ChargingManager {
private:
    ChargingStation* stationsHead;
    int stationCount;

    // Helper: finds best reachable station (free slot preferred; else nearest reachable)
    ChargingStation* findBestStationForRobot(const Robot* robot, const WarehouseGraph& graph,
                                             bool requireFreeSlot, int& outDistance) const;

    // Helper: starts next robot in a station's FIFO queue when a slot becomes free
    void promoteNextQueuedRobot(ChargingStation* station, const WarehouseGraph& graph, RobotFleet& fleet);

public:
    ChargingManager();
    ~ChargingManager();

    ChargingManager(const ChargingManager&) = delete;
    ChargingManager& operator=(const ChargingManager&) = delete;

    // File loading & lookup
    bool loadChargersFromFile(const string& filepath, const WarehouseGraph& graph);
    bool addStation(const string& stationId, const string& locId,
                    int totalSlots, const WarehouseGraph& graph);
    ChargingStation* findStation(const string& stationId) const;
    const ChargingStation* getStationsHead() const { return stationsHead; }
    int getStationCount() const;

    // Core charging operations
    // Sends an eligible robot to charge (starts immediately if free slot, else queues)
    bool sendRobotToCharge(const string& robotId, const WarehouseGraph& graph, RobotFleet& fleet);

    // Completes charging for a specific robot currently in a slot (sets battery 100%, Available, promotes next)
    bool completeChargingForRobot(const string& robotId, const WarehouseGraph& graph, RobotFleet& fleet);

    // Removes a robot from any station's waiting queue and restores status to Available
    bool removeRobotFromQueue(const string& robotId, RobotFleet& fleet);

    // Queries & display
    void findReachableStationInfo(const string& robotId, const WarehouseGraph& graph,
                                  const RobotFleet& fleet) const;
    void displayAllStations() const;

    void clear();
};

#endif // CHARGING_MANAGER_H
