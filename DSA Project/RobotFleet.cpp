#include "RobotFleet.h"
#include "WarehouseGraph.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <iomanip>

using namespace std;

// Robot base class and derived types (Picker, Carrier, HeavyDuty).

Robot::Robot(const string& id, const string& loc, double battery,
             double capacity, RobotStatus st, const string& task)
    : robotId(id), currentLocation(loc), batteryLevel(battery),
      maxCapacity(capacity), status(st), assignedTask(task) {}

Robot::~Robot() {}

const string& Robot::getId() const { return robotId; }
const string& Robot::getCurrentLocation() const { return currentLocation; }
double Robot::getBatteryLevel() const { return batteryLevel; }
double Robot::getMaxCapacity() const { return maxCapacity; }
RobotStatus Robot::getStatus() const { return status; }
const string& Robot::getAssignedTask() const { return assignedTask; }

bool Robot::needsCharging() const {
    return batteryLevel < 20.0;
}

void Robot::setCurrentLocation(const string& loc) {
    currentLocation = loc;
}

bool Robot::setBatteryLevel(double battery) {
    if (battery < 0.0 || battery > 100.0) {
        return false;
    }
    batteryLevel = battery;
    return true;
}

void Robot::setStatus(RobotStatus newStatus) {
    status = newStatus;
}

void Robot::setAssignedTask(const string& taskId) {
    assignedTask = taskId;
}

double Robot::calculateLegBatteryConsumption(int distance, double carriedWeight) const {
    if (distance <= 0 || maxCapacity <= 0.0) {
        return 0.0;
    }
    double loadFactor = 1.0 + 0.5 * (carriedWeight / maxCapacity);
    return static_cast<double>(distance) * getBatteryRate() * loadFactor;
}

string Robot::statusToString(RobotStatus st) {
    switch (st) {
    case ROBOT_AVAILABLE:
        return "Available";
    case ROBOT_ASSIGNED:
        return "Assigned";
    case ROBOT_WAITING_CHARGING:
        return "Waiting for Charging";
    case ROBOT_CHARGING:
        return "Charging";
    case ROBOT_UNAVAILABLE:
        return "Unavailable";
    default:
        return "Unknown";
    }
}

bool Robot::parseStatus(const string& text, RobotStatus& outStatus) {
    string upper = Utils::toUpper(Utils::trim(text));
    if (upper == "AVAILABLE") {
        outStatus = ROBOT_AVAILABLE;
        return true;
    }
    if (upper == "ASSIGNED") {
        outStatus = ROBOT_ASSIGNED;
        return true;
    }
    if (upper == "WAITING FOR CHARGING" || upper == "WAITING_FOR_CHARGING") {
        outStatus = ROBOT_WAITING_CHARGING;
        return true;
    }
    if (upper == "CHARGING") {
        outStatus = ROBOT_CHARGING;
        return true;
    }
    if (upper == "UNAVAILABLE") {
        outStatus = ROBOT_UNAVAILABLE;
        return true;
    }
    return false;
}

string Robot::typeToString(RobotType t) {
    switch (t) {
    case TYPE_PICKER:
        return "Picker";
    case TYPE_CARRIER:
        return "Carrier";
    case TYPE_HEAVY_DUTY:
        return "Heavy-duty";
    default:
        return "Unknown";
    }
}

bool Robot::parseType(const string& text, RobotType& outType) {
    string upper = Utils::toUpper(Utils::trim(text));
    if (upper == "PICKER") {
        outType = TYPE_PICKER;
        return true;
    }
    if (upper == "CARRIER") {
        outType = TYPE_CARRIER;
        return true;
    }
    if (upper == "HEAVY-DUTY" || upper == "HEAVYDUTY" || upper == "HEAVY DUTY") {
        outType = TYPE_HEAVY_DUTY;
        return true;
    }
    return false;
}

// Derived Picker robot class methods
Picker::Picker(const string& id, const string& loc, double battery,
               double capacity, RobotStatus st, const string& task)
    : Robot(id, loc, battery, capacity, st, task) {}

RobotType Picker::getType() const { return TYPE_PICKER; }
string Picker::getTypeName() const { return "Picker"; }
double Picker::getBatteryRate() const { return 0.20; }
bool Picker::isEligibleForOrder(double, double maxUnitWeight) const {
    return maxUnitWeight <= 5.0;
}

// Derived Carrier robot class methods
Carrier::Carrier(const string& id, const string& loc, double battery,
                 double capacity, RobotStatus st, const string& task)
    : Robot(id, loc, battery, capacity, st, task) {}

RobotType Carrier::getType() const { return TYPE_CARRIER; }
string Carrier::getTypeName() const { return "Carrier"; }
double Carrier::getBatteryRate() const { return 0.25; }
bool Carrier::isEligibleForOrder(double, double) const {
    return true;
}

// Derived HeavyDuty robot class methods
HeavyDuty::HeavyDuty(const string& id, const string& loc, double battery,
                     double capacity, RobotStatus st, const string& task)
    : Robot(id, loc, battery, capacity, st, task) {}

RobotType HeavyDuty::getType() const { return TYPE_HEAVY_DUTY; }
string HeavyDuty::getTypeName() const { return "Heavy-duty"; }
double HeavyDuty::getBatteryRate() const { return 0.35; }
bool HeavyDuty::isEligibleForOrder(double orderTotalWeight, double maxUnitWeight) const {
    return (orderTotalWeight > 15.0) || (maxUnitWeight > 10.0);
}

// RobotFleet manages the linked list of robots in the warehouse.

RobotFleet::RobotFleet() : head(nullptr), robotCount(0) {}

RobotFleet::~RobotFleet() {
    clear();
}

void RobotFleet::clear() {
    RobotListNode* curr = head;
    while (curr != nullptr) {
        RobotListNode* next = curr->next;
        delete curr->robot;
        delete curr;
        curr = next;
    }
    head = nullptr;
    robotCount = 0;
}

bool RobotFleet::isCapacityValidForType(RobotType type, double capacity) {
    switch (type) {
    case TYPE_PICKER:
        return capacity > 0.0 && capacity <= 15.0;
    case TYPE_CARRIER:
        return capacity >= 15.0 && capacity <= 30.0;
    case TYPE_HEAVY_DUTY:
        return capacity > 0.0 && capacity <= 60.0;
    default:
        return false;
    }
}

Robot* RobotFleet::findRobot(const string& robotId) const {
    RobotListNode* curr = head;
    while (curr != nullptr) {
        if (curr->robot->getId() == robotId) {
            return curr->robot;
        }
        curr = curr->next;
    }
    return nullptr;
}

RobotListNode* RobotFleet::getHead() const {
    return head;
}

int RobotFleet::getRobotCount() const {
    return robotCount;
}

bool RobotFleet::registerRobot(const string& robotId, const string& typeStr,
                               const string& locId, double battery, double capacity,
                               RobotStatus status, const WarehouseGraph& graph) {
    if (!Utils::isValidRobotId(robotId)) {
        cout << "Error: Invalid Robot ID '" << robotId << "' (expected RB + digits).\n";
        return false;
    }
    if (findRobot(robotId) != nullptr) {
        cout << "Error: Robot ID '" << robotId << "' already exists.\n";
        return false;
    }
    RobotType type;
    if (!Robot::parseType(typeStr, type)) {
        cout << "Error: Invalid robot type '" << typeStr << "'. Must be Picker, Carrier, or Heavy-duty.\n";
        return false;
    }
    if (!graph.locationExists(locId)) {
        cout << "Error: Location '" << locId << "' does not exist in warehouse graph.\n";
        return false;
    }
    if (battery < 0.0 || battery > 100.0) {
        cout << "Error: Battery level must be between 0 and 100.\n";
        return false;
    }
    if (!isCapacityValidForType(type, capacity)) {
        cout << "Error: Capacity " << capacity << " kg violates limit for "
                  << Robot::typeToString(type) << " robot.\n";
        return false;
    }

    Robot* newRobot = nullptr;
    if (type == TYPE_PICKER) {
        newRobot = new Picker(robotId, locId, battery, capacity, status);
    } else if (type == TYPE_CARRIER) {
        newRobot = new Carrier(robotId, locId, battery, capacity, status);
    } else {
        newRobot = new HeavyDuty(robotId, locId, battery, capacity, status);
    }

    RobotListNode* node = new RobotListNode(newRobot);
    if (head == nullptr) {
        head = node;
    } else {
        RobotListNode* tail = head;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = node;
    }
    ++robotCount;
    return true;
}

bool RobotFleet::loadRobotsFromFile(const string& filepath, const WarehouseGraph& graph) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open robots file '" << filepath << "'.\n";
        return false;
    }

    string line;
    int loaded = 0;
    while (getline(file, line)) {
        string trimmed = Utils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        string parts[7];
        int count = Utils::splitString(trimmed, '|', parts, 7);
        if (count < 6) {
            cout << "Warning: Skipping malformed robot line: " << trimmed << "\n";
            continue;
        }
        double battery = 0.0;
        double capacity = 0.0;
        RobotStatus status;
        if (!Utils::tryParseDouble(parts[3], battery) ||
            !Utils::tryParseDouble(parts[4], capacity) ||
            !Robot::parseStatus(parts[5], status)) {
            cout << "Warning: Invalid robot values in line: " << trimmed << "\n";
            continue;
        }
        if (registerRobot(parts[0], parts[1], parts[2], battery, capacity, status, graph)) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " robots from " << filepath << ".\n";
    return true;
}

bool RobotFleet::updateBatteryLevel(const string& robotId, double newBattery) {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    if (!r->setBatteryLevel(newBattery)) {
        cout << "Error: Battery level must be between 0.0 and 100.0.\n";
        return false;
    }
    return true;
}

bool RobotFleet::assignRobotToTask(const string& robotId, const string& taskId) {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    if (!r->getAssignedTask().empty() || r->getStatus() == ROBOT_ASSIGNED) {
        cout << "Error: Robot '" << robotId << "' already holds active assignment '"
                  << r->getAssignedTask() << "'.\n";
        return false;
    }
    if (r->getStatus() != ROBOT_AVAILABLE) {
        cout << "Error: Robot '" << robotId << "' is not Available (current status: "
                  << Robot::statusToString(r->getStatus()) << ").\n";
        return false;
    }
    r->setAssignedTask(taskId);
    r->setStatus(ROBOT_ASSIGNED);
    return true;
}

bool RobotFleet::releaseRobot(const string& robotId) {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    r->setAssignedTask("");
    r->setStatus(ROBOT_AVAILABLE);
    if (r->needsCharging()) {
        cout << "Notice: Robot '" << robotId << "' battery is "
                  << fixed << setprecision(1) << r->getBatteryLevel()
                  << "% (< 20.0%) and needs charging.\n";
    }
    return true;
}

bool RobotFleet::setMaintenanceUnavailable(const string& robotId, string& outOldStatusStr) {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    if (!r->getAssignedTask().empty() || r->getStatus() == ROBOT_ASSIGNED) {
        cout << "Error: Cannot mark robot '" << robotId << "' unavailable while it has an active task.\n";
        return false;
    }
    if (r->getStatus() == ROBOT_CHARGING || r->getStatus() == ROBOT_WAITING_CHARGING) {
        cout << "Error: Cannot mark robot '" << robotId << "' unavailable while charging or waiting to charge.\n";
        return false;
    }
    if (r->getStatus() == ROBOT_UNAVAILABLE) {
        cout << "Robot '" << robotId << "' is already Unavailable.\n";
        return false;
    }
    outOldStatusStr = Robot::statusToString(r->getStatus());
    r->setStatus(ROBOT_UNAVAILABLE);
    return true;
}

bool RobotFleet::returnFromMaintenance(const string& robotId, string& outOldStatusStr) {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Error: Robot '" << robotId << "' not found.\n";
        return false;
    }
    if (!r->getAssignedTask().empty() || r->getStatus() == ROBOT_ASSIGNED || r->getStatus() == ROBOT_CHARGING) {
        cout << "Error: Robot '" << robotId << "' has an active task or is currently charging.\n";
        return false;
    }
    if (r->getStatus() != ROBOT_UNAVAILABLE) {
        cout << "Error: Robot '" << robotId << "' is not marked Unavailable.\n";
        return false;
    }
    outOldStatusStr = Robot::statusToString(r->getStatus());
    r->setStatus(ROBOT_AVAILABLE);
    return true;
}

void RobotFleet::displayAllRobots() const {
    if (head == nullptr) {
        cout << "No robots registered in fleet.\n";
        return;
    }
    cout << "\n--- Robot Fleet (" << robotCount << " Robots) ---\n";
    cout << left << setw(8) << "ID"
              << setw(12) << "Type"
              << setw(10) << "Location"
              << right << setw(10) << "Battery"
              << setw(10) << "MaxCap" << "   "
              << left << setw(22) << "Status"
              << "Task\n";
    cout << string(82, '-') << "\n";

    RobotListNode* curr = head;
    while (curr != nullptr) {
        Robot* r = curr->robot;
        cout << left << setw(8) << r->getId()
                  << setw(12) << r->getTypeName()
                  << setw(10) << r->getCurrentLocation()
                  << right << setw(9) << fixed << setprecision(1) << r->getBatteryLevel() << "%"
                  << setw(7) << fixed << setprecision(1) << r->getMaxCapacity() << " kg" << "   "
                  << left << setw(22) << Robot::statusToString(r->getStatus())
                  << (r->getAssignedTask().empty() ? "-" : r->getAssignedTask()) << "\n";
        curr = curr->next;
    }
}

void RobotFleet::displayAvailableRobots() const {
    cout << "\n--- Available Robots ---\n";
    int shown = 0;
    RobotListNode* curr = head;
    while (curr != nullptr) {
        Robot* r = curr->robot;
        if (r->getStatus() == ROBOT_AVAILABLE) {
            ++shown;
            cout << " - " << r->getId() << " (" << r->getTypeName()
                      << ") | Loc: " << r->getCurrentLocation()
                      << " | Battery: " << fixed << setprecision(1) << r->getBatteryLevel() << "%"
                      << " | Cap: " << r->getMaxCapacity() << " kg"
                      << (r->needsCharging() ? " [NEEDS CHARGING]" : "") << "\n";
        }
        curr = curr->next;
    }
    if (shown == 0) {
        cout << "No available robots at the moment.\n";
    }
}

void RobotFleet::displayRobotsNeedingCharging() const {
    cout << "\n--- Robots Requiring Charging (Battery < 20.0%) ---\n";
    int shown = 0;
    RobotListNode* curr = head;
    while (curr != nullptr) {
        Robot* r = curr->robot;
        if (r->needsCharging()) {
            ++shown;
            cout << " - " << r->getId() << " (" << r->getTypeName()
                      << ") | Loc: " << r->getCurrentLocation()
                      << " | Battery: " << fixed << setprecision(1) << r->getBatteryLevel() << "%"
                      << " | Status: " << Robot::statusToString(r->getStatus()) << "\n";
        }
        curr = curr->next;
    }
    if (shown == 0) {
        cout << "No robots currently have battery below 20.0%.\n";
    }
}

void RobotFleet::displayRobotDetails(const string& robotId) const {
    Robot* r = findRobot(robotId);
    if (r == nullptr) {
        cout << "Robot '" << robotId << "' not found.\n";
        return;
    }
    cout << "\nRobot ID      : " << r->getId() << "\n";
    cout << "Type          : " << r->getTypeName() << "\n";
    cout << "Location      : " << r->getCurrentLocation() << "\n";
    cout << "Battery       : " << fixed << setprecision(1) << r->getBatteryLevel() << "%"
              << (r->needsCharging() ? " (Needs Charging)" : "") << "\n";
    cout << "Max Capacity  : " << r->getMaxCapacity() << " kg\n";
    cout << "Battery Rate  : " << setprecision(2) << r->getBatteryRate() << " %/unit\n";
    cout << "Status        : " << Robot::statusToString(r->getStatus()) << "\n";
    cout << "Assigned Task : " << (r->getAssignedTask().empty() ? "(none)" : r->getAssignedTask()) << "\n";
}
