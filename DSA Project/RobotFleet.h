#ifndef ROBOT_FLEET_H
#define ROBOT_FLEET_H

#include <string>

using namespace std;

class WarehouseGraph;

// Module 4: Robot inheritance hierarchy (Picker, Carrier, HeavyDuty) in a singly-linked list.

enum RobotStatus {
    ROBOT_AVAILABLE = 1,
    ROBOT_ASSIGNED = 2,
    ROBOT_WAITING_CHARGING = 3,
    ROBOT_CHARGING = 4,
    ROBOT_UNAVAILABLE = 5
};

enum RobotType {
    TYPE_PICKER = 1,
    TYPE_CARRIER = 2,
    TYPE_HEAVY_DUTY = 3
};

// Abstract base class representing a warehouse robot
class Robot {
protected:
    string robotId;
    string currentLocation;
    double batteryLevel;
    double maxCapacity;
    RobotStatus status;
    string assignedTask;

public:
    Robot(const string& id, const string& loc, double battery,
          double capacity, RobotStatus st, const string& task = "");
    virtual ~Robot();

    // Polymorphic behavior implemented by derived robot types
    virtual RobotType getType() const = 0;
    virtual string getTypeName() const = 0;
    virtual double getBatteryRate() const = 0;
    virtual bool isEligibleForOrder(double orderTotalWeight, double maxUnitWeight) const = 0;

    // Getters
    const string& getId() const;
    const string& getCurrentLocation() const;
    double getBatteryLevel() const;
    double getMaxCapacity() const;
    RobotStatus getStatus() const;
    const string& getAssignedTask() const;
    bool needsCharging() const; // True when battery < 20.0%

    // Setters / state transitions
    void setCurrentLocation(const string& loc);
    bool setBatteryLevel(double battery);
    void setStatus(RobotStatus newStatus);
    void setAssignedTask(const string& taskId);

    // Battery formula (Global Rules Section 3):
    // distance * rate * (1 + 0.5 * carriedWeight / maxCapacity)
    double calculateLegBatteryConsumption(int distance, double carriedWeight) const;

    static string statusToString(RobotStatus st);
    static bool parseStatus(const string& text, RobotStatus& outStatus);
    static string typeToString(RobotType t);
    static bool parseType(const string& text, RobotType& outType);
};

// Light-duty robot (capacity <= 15 kg, max item weight <= 5 kg)
class Picker : public Robot {
public:
    Picker(const string& id, const string& loc, double battery,
           double capacity, RobotStatus st, const string& task = "");
    RobotType getType() const override;
    string getTypeName() const override;
    double getBatteryRate() const override;
    bool isEligibleForOrder(double orderTotalWeight, double maxUnitWeight) const override;
};

// Mid-capacity robot (15-30 kg) with no unit weight limit
class Carrier : public Robot {
public:
    Carrier(const string& id, const string& loc, double battery,
            double capacity, RobotStatus st, const string& task = "");
    RobotType getType() const override;
    string getTypeName() const override;
    double getBatteryRate() const override;
    bool isEligibleForOrder(double orderTotalWeight, double maxUnitWeight) const override;
};

// High-capacity robot (<= 60 kg) restricted to heavy orders (> 15 kg or item > 10 kg)
class HeavyDuty : public Robot {
public:
    HeavyDuty(const string& id, const string& loc, double battery,
              double capacity, RobotStatus st, const string& task = "");
    RobotType getType() const override;
    string getTypeName() const override;
    double getBatteryRate() const override;
    bool isEligibleForOrder(double orderTotalWeight, double maxUnitWeight) const override;
};

// Linked list wrapper node for the robot fleet
struct RobotListNode {
    Robot* robot;
    RobotListNode* next;

    RobotListNode(Robot* r) : robot(r), next(nullptr) {}
};

// Manages the singly-linked list of all registered robots in the warehouse
class RobotFleet {
private:
    RobotListNode* head;
    int robotCount;

    static bool isCapacityValidForType(RobotType type, double capacity);

public:
    RobotFleet();
    ~RobotFleet();

    RobotFleet(const RobotFleet&) = delete;
    RobotFleet& operator=(const RobotFleet&) = delete;

    // File loading
    bool loadRobotsFromFile(const string& filepath, const WarehouseGraph& graph);

    // Registration & search
    bool registerRobot(const string& robotId, const string& typeStr,
                       const string& locId, double battery, double capacity,
                       RobotStatus status, const WarehouseGraph& graph);
    Robot* findRobot(const string& robotId) const;
    RobotListNode* getHead() const;
    int getRobotCount() const;

    // Fleet operations
    bool updateBatteryLevel(const string& robotId, double newBattery);
    bool assignRobotToTask(const string& robotId, const string& taskId);
    bool releaseRobot(const string& robotId);

    // Maintenance toggling (Module 4 & Module 8)
    // Records oldStatus in outOldStatus for Undo stack
    bool setMaintenanceUnavailable(const string& robotId, string& outOldStatusStr);
    bool returnFromMaintenance(const string& robotId, string& outOldStatusStr);

    // Display operations
    void displayAllRobots() const;
    void displayAvailableRobots() const;
    void displayRobotsNeedingCharging() const;
    void displayRobotDetails(const string& robotId) const;

    void clear();
};

#endif // ROBOT_FLEET_H
