#ifndef VISUALIZER_H
#define VISUALIZER_H

#include <SFML/Graphics.hpp>
#include <string>
#include "WarehouseGraph.h"

using namespace std;

class WarehouseSystem;
struct Order;
struct OrderQueueNode;
struct PickingPlan;

// Coordinate entry for a warehouse location mapped onto the 2D canvas
struct MapNodeCoord {
    string locationId;
    int zoneType;
    float x;
    float y;
};

// One step in an animated robot picking trip (route vertex or stop pause)
struct TripAnimWaypoint {
    string locationId;
    float x;
    float y;
    bool isRackStop;
    bool isPackingStop;
    string rackId;
    string productId;
    int pickQuantity;
    double cargoWeightDelta;
    double legBatteryCost;
    int legDistance;
    TripAnimWaypoint* next;

    TripAnimWaypoint(const string& loc, float px, float py)
        : locationId(loc), x(px), y(py), isRackStop(false), isPackingStop(false),
          pickQuantity(0), cargoWeightDelta(0.0), legBatteryCost(0.0),
          legDistance(0), next(nullptr) {}
};

// Floating upward status text popup (e.g., "Picked +5 P101" or "Delivered!")
struct FloatingPopup {
    string text;
    float x;
    float y;
    float timer;
    float duration;
    sf::Color color;
    FloatingPopup* next;

    FloatingPopup(const string& msg, float px, float py, float dur, sf::Color col)
        : text(msg), x(px), y(py), timer(0.0f), duration(dur), color(col), next(nullptr) {}
};

// Temporary highlight halo for admin updates, blocked edges, and undo operations
struct VisualFlash {
    bool isEdgeFlash;
    string id1;
    string id2;
    float timer;
    float duration;
    sf::Color color;
    string label;
    VisualFlash* next;

    VisualFlash(bool edgeFlash, const string& a, const string& b, float dur,
                sf::Color col, const string& lbl)
        : isEdgeFlash(edgeFlash), id1(a), id2(b), timer(0.0f), duration(dur),
          color(col), label(lbl), next(nullptr) {}
};

// Expanding concentric ripple waves triggered when a node is clicked
struct NodePopWave {
    string locationId;
    float timer;
    float duration;
    sf::Color color;
    NodePopWave* next;

    NodePopWave(const string& loc, float dur, sf::Color col)
        : locationId(loc), timer(0.0f), duration(dur), color(col), next(nullptr) {}
};

// Clickable UI region registered each frame for hit-testing
struct HudClickRegion {
    sf::FloatRect bounds;
    int actionCode;
    string payload;
};

// Modal text input dialog state supporting up to 5 input fields
struct VisualizerModal {
    int modalType;
    string title;
    string labels[5];
    string values[5];
    int fieldCount;
    int activeField;

    VisualizerModal() : modalType(0), fieldCount(0), activeField(0) {}
};

const int MAX_HUD_REGIONS = 256;

// Active screen views inside the visualizer window
enum VisScreen {
    VS_TITLE = 0,
    VS_OPTIONS = 1,
    VS_DASHBOARD = 2
};

// Studio Light (White/Cool-Slate/Indigo) SFML 2.6.2 visualizer and delta-time animator
// reading live state directly from WarehouseSystem's custom data structures without STL containers.
class Visualizer {
private:
    sf::RenderWindow window;
    sf::Font font;
    bool fontLoaded;

    // Camera state for scrolling and zooming the warehouse map viewport
    sf::View mapView;
    sf::FloatRect mapViewportRect;
    sf::FloatRect vertScrollTrack;
    sf::FloatRect horizScrollTrack;
    float zoomLevel;
    sf::Vector2f camCenter;
    float worldMinX;
    float worldMinY;
    float worldMaxX;
    float worldMaxY;
    bool draggingMap;
    bool draggingVertThumb;
    bool draggingHorizThumb;
    sf::Vector2i lastMousePixel;

    // Cached 2D node layout array rebuilt automatically when locations change
    MapNodeCoord* nodeCoords;
    int nodeCoordCount;

    // Screen navigation, options toggles & interactive selection state
    VisScreen currentScreen;
    VisScreen returnScreen;
    bool animationsEnabled;
    bool soundEnabled;
    string optionsNotice;
    string selectedLoc1;
    string selectedLoc2;
    string selectedRobotId;
    string selectedOrderId;
    string statusText;
    bool statusIsError;
    bool hamburgerOpen;
    bool avlOverlayOpen;
    bool switchToConsoleRequested;

    // Synthesized in-memory PCM WAV sound buffers (zero external files)
    unsigned char* clickSoundWav;
    unsigned char* successSoundWav;
    unsigned char* errorSoundWav;

    // Active plan preview / shortage state inside dashboard
    PickingPlan* previewPlan;
    Order* previewOrder;
    Order* shortageOrder;
    bool awaitingShortageChoice;

    // Animation speed: 0 = 1x, 1 = 2x, 2 = Skip
    int speedMode;
    float elapsedClock;

    // 1) Pathfinding highlight animation state (Modules 1 & 5)
    RouteResult pathAnimRoute;
    bool pathAnimActive;
    float pathAnimEdgeProgress;
    bool pathIsBfsHighlight;

    // 2) Live robot picking & delivery animation state (Module 6)
    bool tripAnimActive;
    Order* tripAnimOrder;
    string tripAnimRobotId;
    TripAnimWaypoint* tripWaypointsHead;
    TripAnimWaypoint* tripCurrWaypoint;
    float tripEdgeT;
    float tripPauseTimer;
    sf::Vector2f tripRobotPos;
    double tripAnimBattery;
    double tripAnimCargo;
    double tripAnimMaxCap;
    int tripAnimTotalDist;
    int tripAnimDoneDist;

    // 3) Charging queue-to-slot slide animation state (Module 7)
    bool chargeSlideActive;
    string chargeSlideRobotId;
    sf::Vector2f chargeSlideStart;
    sf::Vector2f chargeSlideEnd;
    float chargeSlideT;

    // 4) Linked lists for floating popups, flash effects, and node click pop waves
    FloatingPopup* popupsHead;
    VisualFlash* flashesHead;
    NodePopWave* popWavesHead;

    // Modal & clickable region table
    VisualizerModal modal;
    HudClickRegion regions[MAX_HUD_REGIONS];
    int regionCount;

    // Window & camera helpers
    void initWindowAndFont();
    void rebuildNodeLayout(const WarehouseGraph& graph);
    bool findNodeScreenPos(const string& locId, float& outX, float& outY) const;
    void fitCameraToWorld();
    void clampCamera();
    void applyMapView();
    sf::FloatRect getVertThumbRect() const;
    sf::FloatRect getHorizThumbRect() const;
    float getSpeedMultiplier() const;

    // Animation control & update helpers
    void clearTripWaypoints();
    void clearPopupsAndFlashes();
    void addFloatingPopup(const string& msg, float x, float y, sf::Color col, float dur = 1.4f);
    void addFlashLocation(const string& locId, sf::Color col, const string& lbl);
    void addFlashEdge(const string& loc1, const string& loc2, sf::Color col, const string& lbl);
    void addNodePopWave(const string& locId, sf::Color col, float dur = 0.85f);
    void startPathAnimation(const RouteResult& route, bool isBfs);
    bool startTripAnimation(WarehouseSystem& sys, Order* order);
    void finishTripExecutionNow(WarehouseSystem& sys);
    void advanceTripAnimation(WarehouseSystem& sys, float dt);

    // Sound synthesis helpers
    void initSoundBuffers();
    void playUiSound(int kind);

    // Drawing helpers
    void setStatus(const string& msg, bool isErr = false);
    void registerRegion(const sf::FloatRect& rect, int code, const string& payload = "");
    void drawBox(const sf::FloatRect& rect, sf::Color fill, sf::Color outline, float thickness = 1.5f);
    void drawElevatedCard(const sf::FloatRect& rect, sf::Color accentColor, bool isHighlighted);
    void drawPillBadge(const string& str, float x, float y, float h, sf::Color fill,
                       sf::Color border, sf::Color txtCol, unsigned int fontSize, bool rightAlign);
    void drawTextLeft(const string& str, float x, float y, unsigned int size, sf::Color col, bool bold = false);
    void drawTextRight(const string& str, float rightX, float y, unsigned int size, sf::Color col, bool bold = false);
    void drawTextCenter(const string& str, const sf::FloatRect& rect, unsigned int size, sf::Color col, bool bold = false);
    void drawThickLine(sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color col);
    void drawDashedBlockedLine(sf::Vector2f a, sf::Vector2f b, sf::Color col);
    bool computeEdgeCurve(const string& id1, const string& id2, sf::Vector2f p1, sf::Vector2f p2,
                          sf::Vector2f& outCtrl, sf::Vector2f& outMid) const;
    sf::Vector2f drawEdgeBezier(sf::Vector2f p1, sf::Vector2f ctrl, sf::Vector2f p2, bool isCurved,
                                float thickness, sf::Color col, float maxT = 1.0f);
    void drawDashedEdgeBezier(sf::Vector2f p1, sf::Vector2f ctrl, sf::Vector2f p2, bool isCurved, sf::Color col);
    void drawHamburgerIcon(float x, float y, float w, float h, sf::Color col);
    void drawRobotShape(int robotType, sf::Vector2f center, float size, sf::Color fill, sf::Color outline);
    void drawRobotMiniBar(sf::Vector2f center, float width, double batteryPct);

    // Frame sections & screens
    void renderTitleScreen(WarehouseSystem& sys);
    void renderOptionsScreen();
    void renderFrame(WarehouseSystem& sys);
    void renderTopBar(WarehouseSystem& sys);
    void renderMapCanvas(WarehouseSystem& sys);
    void renderMapOverlayControls();
    void renderBottomActionBar();
    void renderRightHudPanel(WarehouseSystem& sys);
    void renderHamburgerDrawer();
    void renderAVLOverlay(WarehouseSystem& sys);
    void renderModalDialog();

    // Event & action handlers
    void openModal(int modalType);
    void submitModal(WarehouseSystem& sys);
    void handleMouseDown(WarehouseSystem& sys, sf::Vector2i pixelPos, sf::Mouse::Button btn);
    void handleMouseMove(sf::Vector2i pixelPos);
    void handleMouseUp();
    void handleMouseWheel(sf::Vector2i pixelPos, float delta, bool shiftDown);
    void handleAction(WarehouseSystem& sys, int code, const string& payload);
    void tryPlanNextOrder(WarehouseSystem& sys, OrderQueueNode* startNode, bool allowPartial);

public:
    Visualizer();
    ~Visualizer();

    Visualizer(const Visualizer&) = delete;
    Visualizer& operator=(const Visualizer&) = delete;

    // Launches the interactive SFML 2D Visualizer; returns true if user switched to Console Mode
    bool runInteractive(WarehouseSystem& sys, bool showTitleScreen = true);

    // Single-action animation windows callable cleanly from Console Mode
    void showRouteWindow(WarehouseSystem& sys, const string& startId, const string& endId, bool isBfs);
    void showTripWindow(WarehouseSystem& sys, Order* order);
    void showChargingWindow(WarehouseSystem& sys, const string& completedRobotId,
                            const string& promotedRobotId, const string& stationId, int slotIndex);
    void showUndoWindow(WarehouseSystem& sys, const string& kind,
                        const string& id1, const string& id2);
};

#endif
