#ifndef WAREHOUSE_GRAPH_H
#define WAREHOUSE_GRAPH_H

#include <string>

using namespace std;

// Module 1: Warehouse graph represented with manual adjacency lists and rack mappings.

enum LocationType {
    LOC_RACK = 1,
    LOC_PACKING = 2,
    LOC_CHARGING = 3
};

// Adjacency list edge node representing an undirected pathway to a neighbor
struct PathwayEdge {
    string neighborId;
    int distance;
    bool isOpen; // true = OPEN, false = BLOCKED
    PathwayEdge* next;

    PathwayEdge(const string& nbr, int dist, bool open)
        : neighborId(nbr), distance(dist), isOpen(open), next(nullptr) {}
};

// Graph vertex node representing a warehouse location
struct LocationNode {
    string id;
    LocationType type;
    string name;
    PathwayEdge* edgesHead;
    LocationNode* next;

    LocationNode(const string& locId, LocationType locType, const string& locName)
        : id(locId), type(locType), name(locName), edgesHead(nullptr), next(nullptr) {}
};

// Linked list node mapping each storage rack (RK##) to its installed location (L##)
struct RackMappingNode {
    string rackId;
    string locationId;
    RackMappingNode* next;

    RackMappingNode(const string& rk, const string& loc)
        : rackId(rk), locationId(loc), next(nullptr) {}
};

// Stores a shortest route computed by Dijkstra's algorithm with manual memory management
struct RouteResult {
    bool reachable;
    int totalDistance;
    int pathLength;       // Number of locations in the sequence
    string* pathIds; // Dynamically allocated array of location IDs

    RouteResult();
    RouteResult(const RouteResult& other);
    RouteResult& operator=(const RouteResult& other);
    ~RouteResult();

    void clear();
    void allocatePath(int length);
    void display() const;
};

class WarehouseGraph {
private:
    LocationNode* locationsHead;
    int locationCount;

    RackMappingNode* racksHead;
    int rackCount;

    // Internal helper: finds edge node from src -> dst
    PathwayEdge* findEdge(LocationNode* src, const string& dstId) const;

    // Internal helper: deletes edge dstId from src's adjacency list
    bool removeDirectedEdge(LocationNode* src, const string& dstId);

    // Internal helper: converts LocationType enum to readable string
    static string locationTypeToString(LocationType type);
    static bool parseLocationType(const string& text, LocationType& outType);

    // Internal helper for Dijkstra tie-breaking: compares two candidate paths
    // lexicographically when distance and hop count are both tied.
    int compareCandidatePaths(int uIdx, int oldParentIdx,
                              const int* parentArr, LocationNode** nodeArr, int hops) const;

public:
    WarehouseGraph();
    ~WarehouseGraph();

    WarehouseGraph(const WarehouseGraph&) = delete;
    WarehouseGraph& operator=(const WarehouseGraph&) = delete;

    // File loading operations
    bool loadLocationsFromFile(const string& filepath);
    bool loadPathwaysFromFile(const string& filepath);
    bool loadRacksFromFile(const string& filepath);

    // Location & rack queries
    LocationNode* findLocation(const string& locId) const;
    bool locationExists(const string& locId) const;
    int getLocationCount() const;
    LocationNode* getLocationsHead() const;

    bool rackExists(const string& rackId) const;
    string getRackLocation(const string& rackId) const;
    int getRackCount() const;
    RackMappingNode* getRacksHead() const;

    // Graph modification operations
    bool addLocation(const string& locId, LocationType type, const string& name);
    bool addLocationFromInput(const string& locId, const string& typeStr, const string& name);
    bool addPathway(const string& loc1, const string& loc2, int distance, bool isOpen = true);
    bool removePathway(const string& loc1, const string& loc2);
    bool blockPathway(const string& loc1, const string& loc2);
    bool reopenPathway(const string& loc1, const string& loc2);
    bool isPathwayOpen(const string& loc1, const string& loc2) const;
    bool pathwayExists(const string& loc1, const string& loc2) const;

    // Display operations
    void displayAllLocations() const;
    void displayLocationDetails(const string& locId) const;

    // Graph traversal & shortest path algorithms (ignore BLOCKED pathways)
    bool areConnectedBFS(const string& startId, const string& endId) const;
    RouteResult findUnweightedPathBFS(const string& startId, const string& endId) const;
    RouteResult findShortestRouteDijkstra(const string& startId, const string& endId) const;

    // Helper: finds nearest reachable PACKING station from a given location
    // Tie-break: smaller distance, then fewer hops, then smaller LocationID
    string findNearestPackingStation(const string& fromLocId, RouteResult& outRoute) const;

    void clear();
};

#endif // WAREHOUSE_GRAPH_H
