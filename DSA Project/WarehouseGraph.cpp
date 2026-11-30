#include "WarehouseGraph.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <climits>

using namespace std;

// RouteResult holds a dynamically allocated shortest path returned by Dijkstra.

RouteResult::RouteResult()
    : reachable(false), totalDistance(0), pathLength(0), pathIds(nullptr) {}

RouteResult::RouteResult(const RouteResult& other)
    : reachable(other.reachable), totalDistance(other.totalDistance),
      pathLength(other.pathLength), pathIds(nullptr) {
    if (other.pathIds != nullptr && other.pathLength > 0) {
        pathIds = new string[other.pathLength];
        for (int i = 0; i < other.pathLength; ++i) {
            pathIds[i] = other.pathIds[i];
        }
    }
}

RouteResult& RouteResult::operator=(const RouteResult& other) {
    if (this == &other) {
        return *this;
    }
    clear();
    reachable = other.reachable;
    totalDistance = other.totalDistance;
    pathLength = other.pathLength;
    if (other.pathIds != nullptr && other.pathLength > 0) {
        pathIds = new string[other.pathLength];
        for (int i = 0; i < other.pathLength; ++i) {
            pathIds[i] = other.pathIds[i];
        }
    }
    return *this;
}

RouteResult::~RouteResult() {
    clear();
}

void RouteResult::clear() {
    delete[] pathIds;
    pathIds = nullptr;
    pathLength = 0;
    totalDistance = 0;
    reachable = false;
}

void RouteResult::allocatePath(int length) {
    delete[] pathIds;
    pathIds = nullptr;
    pathLength = length;
    if (length > 0) {
        pathIds = new string[length];
    }
}

void RouteResult::display() const {
    if (!reachable || pathLength <= 0 || pathIds == nullptr) {
        cout << "No open route exists between the specified locations.\n";
        return;
    }
    cout << "Route: ";
    for (int i = 0; i < pathLength; ++i) {
        cout << pathIds[i];
        if (i + 1 < pathLength) {
            cout << " -> ";
        }
    }
    cout << " (Total distance: " << totalDistance << " units)\n";
}

// WarehouseGraph methods

WarehouseGraph::WarehouseGraph()
    : locationsHead(nullptr), locationCount(0), racksHead(nullptr), rackCount(0) {}

WarehouseGraph::~WarehouseGraph() {
    clear();
}

void WarehouseGraph::clear() {
    // Free all location nodes and their adjacency lists
    LocationNode* currLoc = locationsHead;
    while (currLoc != nullptr) {
        PathwayEdge* currEdge = currLoc->edgesHead;
        while (currEdge != nullptr) {
            PathwayEdge* nextEdge = currEdge->next;
            delete currEdge;
            currEdge = nextEdge;
        }
        LocationNode* nextLoc = currLoc->next;
        delete currLoc;
        currLoc = nextLoc;
    }
    locationsHead = nullptr;
    locationCount = 0;

    // Free all rack-to-location mappings
    RackMappingNode* currRack = racksHead;
    while (currRack != nullptr) {
        RackMappingNode* nextRack = currRack->next;
        delete currRack;
        currRack = nextRack;
    }
    racksHead = nullptr;
    rackCount = 0;
}

string WarehouseGraph::locationTypeToString(LocationType type) {
    switch (type) {
    case LOC_RACK:
        return "RACK";
    case LOC_PACKING:
        return "PACKING";
    case LOC_CHARGING:
        return "CHARGING";
    default:
        return "UNKNOWN";
    }
}

bool WarehouseGraph::parseLocationType(const string& text, LocationType& outType) {
    string upper = Utils::toUpper(Utils::trim(text));
    if (upper == "RACK") {
        outType = LOC_RACK;
        return true;
    }
    if (upper == "PACKING") {
        outType = LOC_PACKING;
        return true;
    }
    if (upper == "CHARGING") {
        outType = LOC_CHARGING;
        return true;
    }
    return false;
}

LocationNode* WarehouseGraph::findLocation(const string& locId) const {
    LocationNode* curr = locationsHead;
    while (curr != nullptr) {
        if (curr->id == locId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

bool WarehouseGraph::locationExists(const string& locId) const {
    return findLocation(locId) != nullptr;
}

int WarehouseGraph::getLocationCount() const {
    return locationCount;
}

LocationNode* WarehouseGraph::getLocationsHead() const {
    return locationsHead;
}

bool WarehouseGraph::rackExists(const string& rackId) const {
    RackMappingNode* curr = racksHead;
    while (curr != nullptr) {
        if (curr->rackId == rackId) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

string WarehouseGraph::getRackLocation(const string& rackId) const {
    RackMappingNode* curr = racksHead;
    while (curr != nullptr) {
        if (curr->rackId == rackId) {
            return curr->locationId;
        }
        curr = curr->next;
    }
    return "";
}

int WarehouseGraph::getRackCount() const {
    return rackCount;
}

RackMappingNode* WarehouseGraph::getRacksHead() const {
    return racksHead;
}

PathwayEdge* WarehouseGraph::findEdge(LocationNode* src, const string& dstId) const {
    if (src == nullptr) {
        return nullptr;
    }
    PathwayEdge* edge = src->edgesHead;
    while (edge != nullptr) {
        if (edge->neighborId == dstId) {
            return edge;
        }
        edge = edge->next;
    }
    return nullptr;
}

bool WarehouseGraph::removeDirectedEdge(LocationNode* src, const string& dstId) {
    if (src == nullptr || src->edgesHead == nullptr) {
        return false;
    }
    PathwayEdge* curr = src->edgesHead;
    PathwayEdge* prev = nullptr;
    while (curr != nullptr) {
        if (curr->neighborId == dstId) {
            if (prev == nullptr) {
                src->edgesHead = curr->next;
            } else {
                prev->next = curr->next;
            }
            delete curr;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

bool WarehouseGraph::addLocation(const string& locId, LocationType type, const string& name) {
    if (!Utils::isValidLocationId(locId)) {
        cout << "Error: Invalid Location ID format '" << locId << "' (expected L + digits).\n";
        return false;
    }
    if (findLocation(locId) != nullptr) {
        cout << "Error: Location '" << locId << "' already exists.\n";
        return false;
    }
    if (Utils::trim(name).empty()) {
        cout << "Error: Location name cannot be empty.\n";
        return false;
    }

    LocationNode* newNode = new LocationNode(locId, type, Utils::trim(name));
    // Insert at tail to preserve file/creation order
    if (locationsHead == nullptr) {
        locationsHead = newNode;
    } else {
        LocationNode* tail = locationsHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = newNode;
    }
    ++locationCount;
    return true;
}

bool WarehouseGraph::addLocationFromInput(const string& locId, const string& typeStr, const string& name) {
    LocationType type;
    if (!parseLocationType(typeStr, type)) {
        cout << "Error: Invalid location type '" << typeStr << "'. Must be RACK, PACKING, or CHARGING.\n";
        return false;
    }
    return addLocation(locId, type, name);
}

bool WarehouseGraph::addPathway(const string& loc1, const string& loc2, int distance, bool isOpen) {
    if (loc1 == loc2) {
        cout << "Error: Cannot add a self-loop pathway on '" << loc1 << "'.\n";
        return false;
    }
    if (distance <= 0) {
        cout << "Error: Pathway distance must be greater than 0.\n";
        return false;
    }
    LocationNode* node1 = findLocation(loc1);
    LocationNode* node2 = findLocation(loc2);
    if (node1 == nullptr || node2 == nullptr) {
        cout << "Error: Both locations must exist before adding a pathway.\n";
        return false;
    }
    if (findEdge(node1, loc2) != nullptr || findEdge(node2, loc1) != nullptr) {
        cout << "Error: Pathway between '" << loc1 << "' and '" << loc2 << "' already exists.\n";
        return false;
    }

    // Add undirected edge to both adjacency lists (insert at tail for clean ordering)
    PathwayEdge* e1 = new PathwayEdge(loc2, distance, isOpen);
    if (node1->edgesHead == nullptr) {
        node1->edgesHead = e1;
    } else {
        PathwayEdge* tail = node1->edgesHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = e1;
    }

    PathwayEdge* e2 = new PathwayEdge(loc1, distance, isOpen);
    if (node2->edgesHead == nullptr) {
        node2->edgesHead = e2;
    } else {
        PathwayEdge* tail = node2->edgesHead;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = e2;
    }

    return true;
}

bool WarehouseGraph::removePathway(const string& loc1, const string& loc2) {
    LocationNode* node1 = findLocation(loc1);
    LocationNode* node2 = findLocation(loc2);
    if (node1 == nullptr || node2 == nullptr) {
        cout << "Error: One or both locations do not exist.\n";
        return false;
    }
    bool removed1 = removeDirectedEdge(node1, loc2);
    bool removed2 = removeDirectedEdge(node2, loc1);
    if (!removed1 || !removed2) {
        cout << "Error: Pathway between '" << loc1 << "' and '" << loc2 << "' does not exist.\n";
        return false;
    }
    return true;
}

bool WarehouseGraph::blockPathway(const string& loc1, const string& loc2) {
    LocationNode* node1 = findLocation(loc1);
    LocationNode* node2 = findLocation(loc2);
    if (node1 == nullptr || node2 == nullptr) {
        cout << "Error: One or both locations do not exist.\n";
        return false;
    }
    PathwayEdge* e1 = findEdge(node1, loc2);
    PathwayEdge* e2 = findEdge(node2, loc1);
    if (e1 == nullptr || e2 == nullptr) {
        cout << "Error: Pathway between '" << loc1 << "' and '" << loc2 << "' does not exist.\n";
        return false;
    }
    if (!e1->isOpen) {
        cout << "Pathway between '" << loc1 << "' and '" << loc2 << "' is already BLOCKED.\n";
        return false;
    }
    e1->isOpen = false;
    e2->isOpen = false;
    return true;
}

bool WarehouseGraph::reopenPathway(const string& loc1, const string& loc2) {
    LocationNode* node1 = findLocation(loc1);
    LocationNode* node2 = findLocation(loc2);
    if (node1 == nullptr || node2 == nullptr) {
        cout << "Error: One or both locations do not exist.\n";
        return false;
    }
    PathwayEdge* e1 = findEdge(node1, loc2);
    PathwayEdge* e2 = findEdge(node2, loc1);
    if (e1 == nullptr || e2 == nullptr) {
        cout << "Error: Pathway between '" << loc1 << "' and '" << loc2 << "' does not exist.\n";
        return false;
    }
    if (e1->isOpen) {
        cout << "Pathway between '" << loc1 << "' and '" << loc2 << "' is already OPEN.\n";
        return false;
    }
    e1->isOpen = true;
    e2->isOpen = true;
    return true;
}

bool WarehouseGraph::isPathwayOpen(const string& loc1, const string& loc2) const {
    LocationNode* node1 = findLocation(loc1);
    if (node1 == nullptr) {
        return false;
    }
    PathwayEdge* e = findEdge(node1, loc2);
    return (e != nullptr && e->isOpen);
}

bool WarehouseGraph::pathwayExists(const string& loc1, const string& loc2) const {
    LocationNode* node1 = findLocation(loc1);
    if (node1 == nullptr) {
        return false;
    }
    return findEdge(node1, loc2) != nullptr;
}

bool WarehouseGraph::loadLocationsFromFile(const string& filepath) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open locations file '" << filepath << "'.\n";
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
            cout << "Warning: Skipping malformed location line: " << trimmed << "\n";
            continue;
        }
        if (addLocationFromInput(parts[0], parts[1], parts[2])) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " locations from " << filepath << ".\n";
    return true;
}

bool WarehouseGraph::loadPathwaysFromFile(const string& filepath) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open pathways file '" << filepath << "'.\n";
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
            cout << "Warning: Skipping malformed pathway line: " << trimmed << "\n";
            continue;
        }
        int dist = 0;
        if (!Utils::tryParseInt(parts[2], dist)) {
            cout << "Warning: Invalid pathway distance in line: " << trimmed << "\n";
            continue;
        }
        string status = Utils::toUpper(parts[3]);
        bool open = true;
        if (status == "OPEN") {
            open = true;
        } else if (status == "BLOCKED") {
            open = false;
        } else {
            cout << "Warning: Invalid pathway status '" << parts[3] << "' in line: " << trimmed << "\n";
            continue;
        }
        if (addPathway(parts[0], parts[1], dist, open)) {
            ++loaded;
        }
    }
    file.close();
    cout << "Loaded " << loaded << " pathways from " << filepath << ".\n";
    return true;
}

bool WarehouseGraph::loadRacksFromFile(const string& filepath) {
    ifstream file(filepath.c_str());
    if (!file.is_open()) {
        cout << "Error: Could not open racks file '" << filepath << "'.\n";
        return false;
    }

    string line;
    int loaded = 0;
    while (getline(file, line)) {
        string trimmed = Utils::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        string parts[3];
        int count = Utils::splitString(trimmed, '|', parts, 3);
        if (count < 2) {
            cout << "Warning: Skipping malformed rack line: " << trimmed << "\n";
            continue;
        }
        string rkId = parts[0];
        string locId = parts[1];
        if (!Utils::isValidRackId(rkId)) {
            cout << "Warning: Invalid Rack ID '" << rkId << "' rejected.\n";
            continue;
        }
        if (rackExists(rkId)) {
            cout << "Warning: Duplicate Rack ID '" << rkId << "' rejected.\n";
            continue;
        }
        LocationNode* loc = findLocation(locId);
        if (loc == nullptr || loc->type != LOC_RACK) {
            cout << "Warning: Rack '" << rkId << "' must map to an existing RACK location (got '" << locId << "').\n";
            continue;
        }

        RackMappingNode* node = new RackMappingNode(rkId, locId);
        if (racksHead == nullptr) {
            racksHead = node;
        } else {
            RackMappingNode* tail = racksHead;
            while (tail->next != nullptr) {
                tail = tail->next;
            }
            tail->next = node;
        }
        ++rackCount;
        ++loaded;
    }
    file.close();
    cout << "Loaded " << loaded << " rack mappings from " << filepath << ".\n";
    return true;
}

void WarehouseGraph::displayAllLocations() const {
    if (locationsHead == nullptr) {
        cout << "No warehouse locations loaded.\n";
        return;
    }
    cout << "\n--- Warehouse Layout (" << locationCount << " Locations) ---\n";
    LocationNode* curr = locationsHead;
    while (curr != nullptr) {
        cout << "[" << curr->id << "] (" << locationTypeToString(curr->type) << ") "
                  << curr->name << "\n";
        PathwayEdge* edge = curr->edgesHead;
        if (edge == nullptr) {
            cout << "    -> No connected pathways\n";
        } else {
            while (edge != nullptr) {
                cout << "    -> " << edge->neighborId
                          << " | dist: " << edge->distance
                          << " | status: " << (edge->isOpen ? "OPEN" : "[BLOCKED]") << "\n";
                edge = edge->next;
            }
        }
        curr = curr->next;
    }
}

void WarehouseGraph::displayLocationDetails(const string& locId) const {
    LocationNode* loc = findLocation(locId);
    if (loc == nullptr) {
        cout << "Location '" << locId << "' not found.\n";
        return;
    }
    cout << "\nLocation ID : " << loc->id << "\n";
    cout << "Type        : " << locationTypeToString(loc->type) << "\n";
    cout << "Name        : " << loc->name << "\n";
    cout << "Pathways    :\n";
    PathwayEdge* edge = loc->edgesHead;
    if (edge == nullptr) {
        cout << "  (none)\n";
    }
    while (edge != nullptr) {
        cout << "  - " << edge->neighborId << " (dist " << edge->distance << ") ["
                  << (edge->isOpen ? "OPEN" : "BLOCKED") << "]\n";
        edge = edge->next;
    }
}

// Local manual FIFO queue node for BFS vertex indices
struct BFSQueueNode {
    int index;
    BFSQueueNode* next;
    BFSQueueNode(int idx) : index(idx), next(nullptr) {}
};

bool WarehouseGraph::areConnectedBFS(const string& startId, const string& endId) const {
    if (locationCount == 0) {
        cout << "Error: Warehouse graph is empty.\n";
        return false;
    }
    LocationNode* startNode = findLocation(startId);
    LocationNode* endNode = findLocation(endId);
    if (startNode == nullptr || endNode == nullptr) {
        cout << "Error: Start or end location does not exist.\n";
        return false;
    }
    if (startId == endId) {
        return true;
    }

    // Map locations to array indices [0 .. locationCount - 1]
    LocationNode** nodes = new LocationNode*[locationCount];
    bool* visited = new bool[locationCount];
    int startIdx = -1;
    int endIdx = -1;

    LocationNode* curr = locationsHead;
    for (int i = 0; i < locationCount; ++i) {
        nodes[i] = curr;
        visited[i] = false;
        if (curr->id == startId) {
            startIdx = i;
        }
        if (curr->id == endId) {
            endIdx = i;
        }
        curr = curr->next;
    }

    // Manual FIFO linked-list queue for BFS
    BFSQueueNode* qFront = new BFSQueueNode(startIdx);
    BFSQueueNode* qRear = qFront;
    visited[startIdx] = true;
    bool found = false;

    while (qFront != nullptr) {
        BFSQueueNode* popped = qFront;
        int u = popped->index;
        qFront = qFront->next;
        if (qFront == nullptr) {
            qRear = nullptr;
        }
        delete popped;

        if (u == endIdx) {
            found = true;
            break;
        }

        // Traverse OPEN edges only
        PathwayEdge* edge = nodes[u]->edgesHead;
        while (edge != nullptr) {
            if (edge->isOpen) {
                // Find neighbor index
                int v = -1;
                for (int i = 0; i < locationCount; ++i) {
                    if (nodes[i]->id == edge->neighborId) {
                        v = i;
                        break;
                    }
                }
                if (v != -1 && !visited[v]) {
                    visited[v] = true;
                    BFSQueueNode* newNode = new BFSQueueNode(v);
                    if (qRear == nullptr) {
                        qFront = qRear = newNode;
                    } else {
                        qRear->next = newNode;
                        qRear = newNode;
                    }
                }
            }
            edge = edge->next;
        }
    }

    // Clean up any remaining queue nodes if early exit occurred
    while (qFront != nullptr) {
        BFSQueueNode* tmp = qFront;
        qFront = qFront->next;
        delete tmp;
    }

    delete[] visited;
    delete[] nodes;
    return found;
}

RouteResult WarehouseGraph::findUnweightedPathBFS(const string& startId, const string& endId) const {
    RouteResult result;
    if (locationCount == 0) {
        return result;
    }
    LocationNode* startNode = findLocation(startId);
    LocationNode* endNode = findLocation(endId);
    if (startNode == nullptr || endNode == nullptr) {
        return result;
    }
    if (startId == endId) {
        result.reachable = true;
        result.totalDistance = 0;
        result.allocatePath(1);
        result.pathIds[0] = startId;
        return result;
    }

    LocationNode** nodes = new LocationNode*[locationCount];
    bool* visited = new bool[locationCount];
    int* parent = new int[locationCount];
    int* edgeDist = new int[locationCount];
    int startIdx = -1;
    int endIdx = -1;

    LocationNode* curr = locationsHead;
    for (int i = 0; i < locationCount; ++i) {
        nodes[i] = curr;
        visited[i] = false;
        parent[i] = -1;
        edgeDist[i] = 0;
        if (curr->id == startId) {
            startIdx = i;
        }
        if (curr->id == endId) {
            endIdx = i;
        }
        curr = curr->next;
    }

    // Manual FIFO linked-list queue for unweighted BFS shortest-hop traversal
    BFSQueueNode* qFront = new BFSQueueNode(startIdx);
    BFSQueueNode* qRear = qFront;
    visited[startIdx] = true;
    bool found = false;

    while (qFront != nullptr) {
        BFSQueueNode* popped = qFront;
        int u = popped->index;
        qFront = qFront->next;
        if (qFront == nullptr) {
            qRear = nullptr;
        }
        delete popped;

        if (u == endIdx) {
            found = true;
            break;
        }

        PathwayEdge* edge = nodes[u]->edgesHead;
        while (edge != nullptr) {
            if (edge->isOpen) {
                int v = -1;
                for (int i = 0; i < locationCount; ++i) {
                    if (nodes[i]->id == edge->neighborId) {
                        v = i;
                        break;
                    }
                }
                if (v != -1 && !visited[v]) {
                    visited[v] = true;
                    parent[v] = u;
                    edgeDist[v] = edge->distance;
                    BFSQueueNode* newNode = new BFSQueueNode(v);
                    if (qRear == nullptr) {
                        qFront = qRear = newNode;
                    } else {
                        qRear->next = newNode;
                        qRear = newNode;
                    }
                }
            }
            edge = edge->next;
        }
    }

    while (qFront != nullptr) {
        BFSQueueNode* tmp = qFront;
        qFront = qFront->next;
        delete tmp;
    }

    if (found) {
        int len = 0;
        int trace = endIdx;
        while (trace != -1) {
            ++len;
            trace = parent[trace];
        }

        result.reachable = true;
        result.allocatePath(len);
        int totalDist = 0;
        trace = endIdx;
        for (int i = len - 1; i >= 0; --i) {
            result.pathIds[i] = nodes[trace]->id;
            totalDist += edgeDist[trace];
            trace = parent[trace];
        }
        result.totalDistance = totalDist;
    }

    delete[] edgeDist;
    delete[] parent;
    delete[] visited;
    delete[] nodes;
    return result;
}

// Compares candidate prefix ending at uIdx against existing prefix ending at oldParentIdx.
// Both prefixes have exact length `hops`. Returns < 0 if candidate is lexicographically smaller.
int WarehouseGraph::compareCandidatePaths(int uIdx, int oldParentIdx,
                                          const int* parentArr, LocationNode** nodeArr, int hops) const {
    if (hops <= 0) {
        return 0;
    }
    string* candPath = new string[hops];
    string* oldPath = new string[hops];

    int currC = uIdx;
    int currO = oldParentIdx;
    for (int i = hops - 1; i >= 0; --i) {
        candPath[i] = (currC >= 0) ? nodeArr[currC]->id : "";
        oldPath[i] = (currO >= 0) ? nodeArr[currO]->id : "";
        currC = (currC >= 0) ? parentArr[currC] : -1;
        currO = (currO >= 0) ? parentArr[currO] : -1;
    }

    int cmp = 0;
    for (int i = 0; i < hops; ++i) {
        if (candPath[i] < oldPath[i]) {
            cmp = -1;
            break;
        }
        if (candPath[i] > oldPath[i]) {
            cmp = 1;
            break;
        }
    }

    delete[] candPath;
    delete[] oldPath;
    return cmp;
}

RouteResult WarehouseGraph::findShortestRouteDijkstra(const string& startId, const string& endId) const {
    RouteResult result;
    if (locationCount == 0) {
        return result;
    }
    LocationNode* startNode = findLocation(startId);
    LocationNode* endNode = findLocation(endId);
    if (startNode == nullptr || endNode == nullptr) {
        return result;
    }

    // Build index table for all graph nodes
    LocationNode** nodes = new LocationNode*[locationCount];
    int* dist = new int[locationCount];
    int* hops = new int[locationCount];
    int* parent = new int[locationCount];
    bool* visited = new bool[locationCount];

    int startIdx = -1;
    int endIdx = -1;
    LocationNode* curr = locationsHead;
    for (int i = 0; i < locationCount; ++i) {
        nodes[i] = curr;
        dist[i] = INT_MAX;
        hops[i] = INT_MAX;
        parent[i] = -1;
        visited[i] = false;
        if (curr->id == startId) {
            startIdx = i;
        }
        if (curr->id == endId) {
            endIdx = i;
        }
        curr = curr->next;
    }

    dist[startIdx] = 0;
    hops[startIdx] = 0;

    // Classic O(V^2) Dijkstra with deterministic tie-breaking:
    // 1) Smaller total distance
    // 2) Fewer locations (hops)
    // 3) Lexicographically smaller path ID sequence
    for (int iter = 0; iter < locationCount; ++iter) {
        int u = -1;
        for (int i = 0; i < locationCount; ++i) {
            if (!visited[i] && dist[i] != INT_MAX) {
                if (u == -1 ||
                    dist[i] < dist[u] ||
                    (dist[i] == dist[u] && hops[i] < hops[u]) ||
                    (dist[i] == dist[u] && hops[i] == hops[u] && nodes[i]->id < nodes[u]->id)) {
                    u = i;
                }
            }
        }

        if (u == -1) {
            break; // Remaining nodes are unreachable
        }
        visited[u] = true;

        if (u == endIdx) {
            break; // Shortest path to destination is finalized
        }

        PathwayEdge* edge = nodes[u]->edgesHead;
        while (edge != nullptr) {
            if (edge->isOpen) {
                int v = -1;
                for (int i = 0; i < locationCount; ++i) {
                    if (nodes[i]->id == edge->neighborId) {
                        v = i;
                        break;
                    }
                }
                if (v != -1 && !visited[v]) {
                    int newDist = dist[u] + edge->distance;
                    int newHops = hops[u] + 1;
                    bool better = false;
                    if (newDist < dist[v]) {
                        better = true;
                    } else if (newDist == dist[v] && newHops < hops[v]) {
                        better = true;
                    } else if (newDist == dist[v] && newHops == hops[v]) {
                        if (compareCandidatePaths(u, parent[v], parent, nodes, newHops) < 0) {
                            better = true;
                        }
                    }

                    if (better) {
                        dist[v] = newDist;
                        hops[v] = newHops;
                        parent[v] = u;
                    }
                }
            }
            edge = edge->next;
        }
    }

    if (dist[endIdx] != INT_MAX) {
        result.reachable = true;
        result.totalDistance = dist[endIdx];
        int length = hops[endIdx] + 1;
        result.allocatePath(length);

        int trace = endIdx;
        for (int i = length - 1; i >= 0; --i) {
            result.pathIds[i] = nodes[trace]->id;
            trace = parent[trace];
        }
    }

    delete[] visited;
    delete[] parent;
    delete[] hops;
    delete[] dist;
    delete[] nodes;
    return result;
}

string WarehouseGraph::findNearestPackingStation(const string& fromLocId, RouteResult& outRoute) const {
    outRoute.clear();
    string bestStation = "";

    LocationNode* curr = locationsHead;
    while (curr != nullptr) {
        if (curr->type == LOC_PACKING) {
            RouteResult candidate = findShortestRouteDijkstra(fromLocId, curr->id);
            if (candidate.reachable) {
                bool better = false;
                if (bestStation.empty()) {
                    better = true;
                } else if (candidate.totalDistance < outRoute.totalDistance) {
                    better = true;
                } else if (candidate.totalDistance == outRoute.totalDistance &&
                           candidate.pathLength < outRoute.pathLength) {
                    better = true;
                } else if (candidate.totalDistance == outRoute.totalDistance &&
                           candidate.pathLength == outRoute.pathLength &&
                           curr->id < bestStation) {
                    better = true;
                }

                if (better) {
                    bestStation = curr->id;
                    outRoute = candidate;
                }
            }
        }
        curr = curr->next;
    }

    return bestStation;
}
