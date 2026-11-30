#include "Visualizer.h"
#include "WarehouseSystem.h"
#include "ProductInventory.h"
#include "OrderManager.h"
#include "RobotFleet.h"
#include "PickingPlanner.h"
#include "ChargingManager.h"
#include "UndoStack.h"
#include "Utils.h"
#include <sstream>
#include <iomanip>
#include <cmath>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#endif

using namespace std;

// Studio Light (Cool Slate / Crisp White / Obsidian / Indigo / Emerald) palette
static const sf::Color COL_WIN_BG(238, 241, 246);        // #EEF1F6 Soft cool-slate backdrop
static const sf::Color COL_MAP_BG(255, 255, 255);        // #FFFFFF Crisp white map canvas
static const sf::Color COL_MAP_GRID(241, 245, 249);      // #F1F5F9 Faint technical map grid lines
static const sf::Color COL_WHITE(255, 255, 255);         // #FFFFFF Crisp white HUD cards & modals
static const sf::Color COL_CARD_INNER(248, 250, 252);    // #F8FAFC Subtle slate-white inner rows
static const sf::Color COL_SEL_ROW(238, 242, 255);       // #EEF2FF Soft periwinkle-indigo active tint
static const sf::Color COL_BORDER(220, 226, 236);        // #DCE2EC Clean hairline slate border
static const sf::Color COL_HEADER_DARK(15, 23, 42);      // #0F172A Deep obsidian header & primary ink
static const sf::Color COL_BTN_DARK(15, 23, 42);         // #0F172A Obsidian dark primary button
static const sf::Color COL_BTN_DARK_HOV(30, 41, 59);     // #1E293B Dark slate button hover
static const sf::Color COL_BTN_SOFT(248, 250, 252);      // #F8FAFC Light ghost action button
static const sf::Color COL_BTN_SOFT_HOV(238, 242, 255);  // #EEF2FF Soft indigo ghost hover
static const sf::Color COL_SCROLL_THUMB(148, 163, 184);  // #94A3B8 Cool slate scrollbar thumb
static const sf::Color COL_TEXT_LIGHT(255, 255, 255);    // #FFFFFF Pure white text on solid pills
static const sf::Color COL_TEXT_DARK(15, 23, 42);        // #0F172A Obsidian primary text
static const sf::Color COL_TEXT_MUTED(100, 116, 139);    // #64748B Muted cool-slate secondary text
static const sf::Color COL_RACK_FILL(238, 242, 255);     // #EEF2FF Soft indigo RACK node fill
static const sf::Color COL_RACK_BORDER(79, 70, 229);     // #4F46E5 Deep indigo RACK node outline
static const sf::Color COL_ACCENT_INDIGO(99, 102, 241);  // #6366F1 Signature periwinkle-indigo accent
static const sf::Color COL_PACK_GREEN(13, 148, 136);     // #0D9488 Emerald-teal (PACKING & primary go)
static const sf::Color COL_PACK_BORDER(15, 118, 110);    // #0F766E Deeper emerald-teal outline
static const sf::Color COL_CHARGE_AMBER(245, 158, 11);   // #F59E0B Clean warm amber (CHARGING)
static const sf::Color COL_CHARGE_BORDER(180, 83, 9);    // #B45309 Deep amber outline & labels
static const sf::Color COL_EDGE_OPEN(148, 163, 184);     // #94A3B8 Cool-slate OPEN pathway
static const sf::Color COL_EDGE_BLOCKED(220, 38, 38);    // #DC2626 High-contrast crimson BLOCKED & alerts
static const sf::Color COL_ROUTE_INDIGO(79, 70, 229);    // #4F46E5 Indigo Dijkstra shortest route
static const sf::Color COL_ROUTE_BFS(16, 185, 129);      // #10B981 Mint-emerald BFS unweighted route
static const sf::Color COL_PICKER(16, 185, 129);         // #10B981 Emerald-green Picker robot
static const sf::Color COL_CARRIER(59, 130, 246);        // #3B82F6 Sky-blue Carrier robot
static const sf::Color COL_HEAVY(99, 102, 241);          // #6366F1 Indigo-violet Heavy-duty robot

// Clickable action identifiers
enum VisAction {
    VA_NONE = 0,
    VA_TOGGLE_MENU = 1,
    VA_BFS = 2,
    VA_DIJKSTRA = 3,
    VA_PLAN_ORDER = 4,
    VA_EXEC_TRIP = 5,
    VA_SPEED_TOGGLE = 6,
    VA_CHARGE_ROBOT = 7,
    VA_FINISH_CHARGE = 8,
    VA_UNDO_TOP = 9,
    VA_RELOAD = 10,
    VA_SWITCH_CONSOLE = 11,
    VA_CLOSE = 12,
    VA_ZOOM_IN = 13,
    VA_ZOOM_OUT = 14,
    VA_FIT_VIEW = 15,
    VA_SCROLL_UP = 16,
    VA_SCROLL_DOWN = 17,
    VA_OPEN_MODAL = 18,
    VA_VIEW_AVL = 19,
    VA_CLOSE_AVL = 20,
    VA_BLOCK_EDGE = 21,
    VA_REOPEN_EDGE = 22,
    VA_REMOVE_EDGE = 23,
    VA_TOGGLE_MAINT = 24,
    VA_RECALC_ROUTE = 25,
    VA_CANCEL_ASSIGN = 26,
    VA_CONFIRM_PLAN = 27,
    VA_DISCARD_PLAN = 28,
    VA_PARTIAL_YES = 29,
    VA_PARTIAL_SKIP = 30,
    VA_SEL_ROBOT = 31,
    VA_SEL_ORDER = 32,
    VA_MODAL_FIELD = 33,
    VA_MODAL_SUBMIT = 34,
    VA_MODAL_CANCEL = 35,
    VA_START_PROGRAM = 36,
    VA_OPEN_OPTIONS = 37,
    VA_OPTIONS_BACK = 38,
    VA_TOGGLE_ANIMATIONS = 39,
    VA_TOGGLE_SOUND = 40,
    VA_TEST_SOUND = 41
};

// Modal dialog types
enum VisModalType {
    VM_NONE = 0,
    VM_ADD_LOC = 1,
    VM_ADD_EDGE = 2,
    VM_UPDATE_STOCK = 3,
    VM_INSERT_PRODUCT = 4,
    VM_ADD_RACK_ENTRY = 5,
    VM_CREATE_ORDER = 6,
    VM_REGISTER_ROBOT = 7
};

// AVL layout helper struct for rendering ProductAVLTree without overlap
struct AvlVisualNode {
    const ProductNode* node;
    float x;
    float y;
    int leftIdx;
    int rightIdx;
};

// Counts total nodes and depth in the AVL tree
static void countAvlTree(const ProductNode* node, int depth, int& outCount, int& outMaxDepth) {
    if (node == nullptr) {
        return;
    }
    ++outCount;
    if (depth > outMaxDepth) {
        outMaxDepth = depth;
    }
    countAvlTree(node->left, depth + 1, outCount, outMaxDepth);
    countAvlTree(node->right, depth + 1, outCount, outMaxDepth);
}

// Assigns non-overlapping in-order coordinates for each AVL node
static int buildAvlLayout(const ProductNode* node, int depth, float leftX, float colStep,
                          float topY, float yStep, int& nextRank, int& writeIdx,
                          AvlVisualNode* arr) {
    if (node == nullptr) {
        return -1;
    }
    int leftIdx = buildAvlLayout(node->left, depth + 1, leftX, colStep, topY, yStep, nextRank, writeIdx, arr);
    int myIdx = writeIdx++;
    arr[myIdx].node = node;
    arr[myIdx].x = leftX + static_cast<float>(nextRank) * colStep;
    arr[myIdx].y = topY + static_cast<float>(depth) * yStep;
    ++nextRank;
    int rightIdx = buildAvlLayout(node->right, depth + 1, leftX, colStep, topY, yStep, nextRank, writeIdx, arr);
    arr[myIdx].leftIdx = leftIdx;
    arr[myIdx].rightIdx = rightIdx;
    return myIdx;
}

// Helper to look up open edge distance between two adjacent locations
static int getDirectEdgeDistance(const WarehouseGraph& graph, const string& locA, const string& locB) {
    LocationNode* n = graph.findLocation(locA);
    if (n == nullptr) {
        return 0;
    }
    PathwayEdge* e = n->edgesHead;
    while (e != nullptr) {
        if (e->neighborId == locB && e->isOpen) {
            return e->distance;
        }
        e = e->next;
    }
    return 0;
}

// Helper to format rack IDs located at a given location node
static string getRacksLabelForLocation(const WarehouseGraph& graph, const string& locId) {
    string result = "";
    RackMappingNode* r = graph.getRacksHead();
    while (r != nullptr) {
        if (r->locationId == locId) {
            if (!result.empty()) {
                result += ",";
            }
            result += r->rackId;
        }
        r = r->next;
    }
    return result;
}

// Evaluates a quadratic Bezier curve B(t) between endpoints a and b using control point ctrl
static sf::Vector2f evalQuadBezier(sf::Vector2f a, sf::Vector2f ctrl, sf::Vector2f b, float t) {
    float u = 1.0f - t;
    float bx = u * u * a.x + 2.0f * u * t * ctrl.x + t * t * b.x;
    float by = u * u * a.y + 2.0f * u * t * ctrl.y + t * t * b.y;
    return sf::Vector2f(bx, by);
}

// Computes shortest distance from point p to segment [a, b]
static float distPointToSegment(sf::Vector2f p, sf::Vector2f a, sf::Vector2f b) {
    sf::Vector2f ab = b - a;
    float lenSq = ab.x * ab.x + ab.y * ab.y;
    if (lenSq < 1e-4f) {
        sf::Vector2f d = p - a;
        return sqrt(d.x * d.x + d.y * d.y);
    }
    float t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq;
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    sf::Vector2f proj(a.x + t * ab.x, a.y + t * ab.y);
    sf::Vector2f diff = p - proj;
    return sqrt(diff.x * diff.x + diff.y * diff.y);
}

// Scores how cleanly a Bezier curve avoids other nodes and zone header space
static float scoreCurveClearance(sf::Vector2f a, sf::Vector2f ctrl, sf::Vector2f b,
                                 const string& id1, const string& id2,
                                 const MapNodeCoord* coords, int count) {
    float minClear = 99999.0f;
    for (int s = 1; s <= 9; ++s) {
        float t = static_cast<float>(s) * 0.1f;
        sf::Vector2f q = evalQuadBezier(a, ctrl, b, t);
        for (int k = 0; k < count; ++k) {
            if (coords[k].locationId == id1 || coords[k].locationId == id2) {
                continue;
            }
            float dx = q.x - coords[k].x;
            float dy = q.y - coords[k].y;
            float d = sqrt(dx * dx + dy * dy);
            if (d < minClear) {
                minClear = d;
            }
        }
        // Discourage bowing up over zone titles at the top of the map
        if (q.y < 76.0f) {
            minClear -= (76.0f - q.y) * 2.5f;
        }
    }
    return minClear;
}

// Formats a RouteResult sequence as "L01 -> L02 -> L04"
static string formatRouteSequence(const RouteResult& route) {
    if (!route.reachable || route.pathLength <= 0 || route.pathIds == nullptr) {
        return "";
    }
    string seq = route.pathIds[0];
    for (int i = 1; i < route.pathLength; ++i) {
        seq += " -> " + route.pathIds[i];
    }
    return seq;
}

// Looks up direct pathway edge between two location IDs if one exists
static PathwayEdge* findDirectEdgeBetween(const WarehouseGraph& graph, const string& id1, const string& id2) {
    LocationNode* n = graph.findLocation(id1);
    if (n == nullptr) {
        return nullptr;
    }
    PathwayEdge* e = n->edgesHead;
    while (e != nullptr) {
        if (e->neighborId == id2) {
            return e;
        }
        e = e->next;
    }
    return nullptr;
}

// Builds a neighbor list string such as "L04(5), L06(7), L09(3)" for the status bar
static string buildNeighborsSummary(const WarehouseGraph& graph, const string& locId) {
    LocationNode* n = graph.findLocation(locId);
    if (n == nullptr || n->edgesHead == nullptr) {
        return "None";
    }
    string summary = "";
    PathwayEdge* e = n->edgesHead;
    while (e != nullptr) {
        if (!summary.empty()) {
            summary += ", ";
        }
        summary += e->neighborId + "(" + to_string(e->distance);
        if (!e->isOpen) {
            summary += ",BLK";
        }
        summary += ")";
        e = e->next;
    }
    return summary;
}

// Writes a 32-bit unsigned integer into a byte buffer in little-endian order
static void writeU32LE(unsigned char* dst, int offset, unsigned int value) {
    dst[offset] = static_cast<unsigned char>(value & 0xFFu);
    dst[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFu);
    dst[offset + 2] = static_cast<unsigned char>((value >> 16) & 0xFFu);
    dst[offset + 3] = static_cast<unsigned char>((value >> 24) & 0xFFu);
}

// Writes a 16-bit unsigned integer into a byte buffer in little-endian order
static void writeU16LE(unsigned char* dst, int offset, unsigned int value) {
    dst[offset] = static_cast<unsigned char>(value & 0xFFu);
    dst[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFu);
}

// Builds a complete 16-bit mono PCM WAV buffer with a 44-byte RIFF header and faded sine wave
static unsigned char* buildPcmWavBuffer(int sampleRate, int durationMs,
                                        double freqStartHz, double freqEndHz, double amplitude) {
    int numSamples = (sampleRate * durationMs) / 1000;
    if (numSamples < 16) {
        numSamples = 16;
    }
    int dataBytes = numSamples * 2;
    int totalBytes = 44 + dataBytes;
    unsigned char* buf = new unsigned char[totalBytes];

    // Canonical 44-byte RIFF / WAVE / fmt / data header
    buf[0] = 'R'; buf[1] = 'I'; buf[2] = 'F'; buf[3] = 'F';
    writeU32LE(buf, 4, static_cast<unsigned int>(totalBytes - 8));
    buf[8] = 'W'; buf[9] = 'A'; buf[10] = 'V'; buf[11] = 'E';
    buf[12] = 'f'; buf[13] = 'm'; buf[14] = 't'; buf[15] = ' ';
    writeU32LE(buf, 16, 16u);
    writeU16LE(buf, 20, 1u); // PCM format
    writeU16LE(buf, 22, 1u); // Mono channel
    writeU32LE(buf, 24, static_cast<unsigned int>(sampleRate));
    writeU32LE(buf, 28, static_cast<unsigned int>(sampleRate * 2));
    writeU16LE(buf, 32, 2u); // Block align
    writeU16LE(buf, 34, 16u); // Bits per sample
    buf[36] = 'd'; buf[37] = 'a'; buf[38] = 't'; buf[39] = 'a';
    writeU32LE(buf, 40, static_cast<unsigned int>(dataBytes));

    double phase = 0.0;
    const double twoPi = 6.28318530717958647692;
    for (int i = 0; i < numSamples; ++i) {
        double progress = static_cast<double>(i) / static_cast<double>(numSamples - 1);
        double instFreq = freqStartHz + (freqEndHz - freqStartHz) * progress;
        phase += (twoPi * instFreq) / static_cast<double>(sampleRate);

        double env = 1.0;
        if (progress < 0.10) {
            env = progress / 0.10;
        } else if (progress > 0.72) {
            env = (1.0 - progress) / 0.28;
        }
        if (env < 0.0) env = 0.0;

        double sampleVal = sin(phase) * amplitude * env * 32767.0;
        if (sampleVal > 32767.0) sampleVal = 32767.0;
        if (sampleVal < -32767.0) sampleVal = -32767.0;

        int sInt = static_cast<int>(sampleVal);
        unsigned int raw = static_cast<unsigned int>(sInt & 0xFFFF);
        writeU16LE(buf, 44 + i * 2, raw);
    }

    return buf;
}

Visualizer::Visualizer()
    : fontLoaded(false),
      mapViewportRect(12.0f, 66.0f, 912.0f, 652.0f),
      vertScrollTrack(928.0f, 68.0f, 14.0f, 650.0f),
      horizScrollTrack(14.0f, 722.0f, 910.0f, 14.0f),
      zoomLevel(1.0f), camCenter(550.0f, 360.0f),
      worldMinX(0.0f), worldMinY(10.0f), worldMaxX(1200.0f), worldMaxY(740.0f),
      draggingMap(false), draggingVertThumb(false), draggingHorizThumb(false),
      nodeCoords(nullptr), nodeCoordCount(0),
      currentScreen(VS_TITLE), returnScreen(VS_TITLE),
      animationsEnabled(true), soundEnabled(true),
      statusText("Ready. Wheel=Zoom, Drag/Scrollbars=Pan, Space=Skip, [Menu]=More options."),
      statusIsError(false),
      hamburgerOpen(false), avlOverlayOpen(false), switchToConsoleRequested(false),
      clickSoundWav(nullptr), successSoundWav(nullptr), errorSoundWav(nullptr),
      previewPlan(nullptr), previewOrder(nullptr), shortageOrder(nullptr),
      awaitingShortageChoice(false),
      speedMode(0), elapsedClock(0.0f),
      pathAnimActive(false), pathAnimEdgeProgress(0.0f), pathIsBfsHighlight(false),
      tripAnimActive(false), tripAnimOrder(nullptr),
      tripWaypointsHead(nullptr), tripCurrWaypoint(nullptr),
      tripEdgeT(0.0f), tripPauseTimer(0.0f),
      tripAnimBattery(100.0), tripAnimCargo(0.0), tripAnimMaxCap(0.0),
      tripAnimTotalDist(0), tripAnimDoneDist(0),
      chargeSlideActive(false), chargeSlideT(0.0f),
      popupsHead(nullptr), flashesHead(nullptr), popWavesHead(nullptr),
      regionCount(0) {
    initSoundBuffers();
}

Visualizer::~Visualizer() {
#ifdef _WIN32
    // Stop any asynchronous memory-buffered sound before freeing PCM arrays
    PlaySoundA(nullptr, nullptr, 0);
#endif
    delete[] clickSoundWav;
    clickSoundWav = nullptr;
    delete[] successSoundWav;
    successSoundWav = nullptr;
    delete[] errorSoundWav;
    errorSoundWav = nullptr;

    delete[] nodeCoords;
    nodeCoords = nullptr;
    delete previewPlan;
    previewPlan = nullptr;
    clearTripWaypoints();
    clearPopupsAndFlashes();
}

void Visualizer::initSoundBuffers() {
    if (clickSoundWav == nullptr) {
        clickSoundWav = buildPcmWavBuffer(22050, 35, 660.0, 620.0, 0.22);
    }
    if (successSoundWav == nullptr) {
        successSoundWav = buildPcmWavBuffer(22050, 130, 523.25, 659.25, 0.28);
    }
    if (errorSoundWav == nullptr) {
        errorSoundWav = buildPcmWavBuffer(22050, 140, 260.0, 210.0, 0.26);
    }
}

void Visualizer::playUiSound(int kind) {
    if (!soundEnabled) {
        return;
    }
#ifdef _WIN32
    const unsigned char* buf = clickSoundWav;
    if (kind == 1) {
        buf = successSoundWav;
    } else if (kind == 2) {
        buf = errorSoundWav;
    }
    if (buf != nullptr) {
        PlaySoundA(reinterpret_cast<const char*>(buf), nullptr,
                   SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
#endif
}

void Visualizer::initWindowAndFont() {
    if (!window.isOpen()) {
        sf::ContextSettings settings;
        settings.antialiasingLevel = 4;
        window.create(sf::VideoMode(1400, 800),
                      "Intelligent Warehouse Robot System - 2D SFML Visualizer",
                      sf::Style::Titlebar | sf::Style::Close, settings);
        window.setFramerateLimit(60);
        window.requestFocus();
    }
    if (!fontLoaded) {
        if (font.loadFromFile("C:/Windows/Fonts/segoeui.ttf") ||
            font.loadFromFile("C:/Windows/Fonts/arial.ttf")) {
            fontLoaded = true;
        }
    }
}

void Visualizer::clearTripWaypoints() {
    while (tripWaypointsHead != nullptr) {
        TripAnimWaypoint* nxt = tripWaypointsHead->next;
        delete tripWaypointsHead;
        tripWaypointsHead = nxt;
    }
    tripCurrWaypoint = nullptr;
}

void Visualizer::clearPopupsAndFlashes() {
    while (popupsHead != nullptr) {
        FloatingPopup* nxt = popupsHead->next;
        delete popupsHead;
        popupsHead = nxt;
    }
    while (flashesHead != nullptr) {
        VisualFlash* nxt = flashesHead->next;
        delete flashesHead;
        flashesHead = nxt;
    }
    while (popWavesHead != nullptr) {
        NodePopWave* nxt = popWavesHead->next;
        delete popWavesHead;
        popWavesHead = nxt;
    }
}

void Visualizer::addFloatingPopup(const string& msg, float x, float y, sf::Color col, float dur) {
    FloatingPopup* p = new FloatingPopup(msg, x, y, dur, col);
    p->next = popupsHead;
    popupsHead = p;
}

void Visualizer::addFlashLocation(const string& locId, sf::Color col, const string& lbl) {
    VisualFlash* f = new VisualFlash(false, locId, "", 1.8f, col, lbl);
    f->next = flashesHead;
    flashesHead = f;
}

void Visualizer::addFlashEdge(const string& loc1, const string& loc2, sf::Color col, const string& lbl) {
    VisualFlash* f = new VisualFlash(true, loc1, loc2, 1.8f, col, lbl);
    f->next = flashesHead;
    flashesHead = f;
}

void Visualizer::addNodePopWave(const string& locId, sf::Color col, float dur) {
    NodePopWave* w = new NodePopWave(locId, dur, col);
    w->next = popWavesHead;
    popWavesHead = w;
}

void Visualizer::setStatus(const string& msg, bool isErr) {
    statusText = msg;
    statusIsError = isErr;
}

void Visualizer::registerRegion(const sf::FloatRect& rect, int code, const string& payload) {
    if (regionCount < MAX_HUD_REGIONS) {
        regions[regionCount].bounds = rect;
        regions[regionCount].actionCode = code;
        regions[regionCount].payload = payload;
        ++regionCount;
    }
}

float Visualizer::getSpeedMultiplier() const {
    if (speedMode == 1) {
        return 2.2f;
    }
    if (speedMode == 2) {
        return 10.0f;
    }
    return 1.0f;
}

void Visualizer::rebuildNodeLayout(const WarehouseGraph& graph) {
    int count = graph.getLocationCount();
    delete[] nodeCoords;
    nodeCoords = nullptr;
    nodeCoordCount = 0;

    if (count <= 0) {
        worldMinX = 0.0f;
        worldMinY = 10.0f;
        worldMaxX = 912.0f;
        worldMaxY = 652.0f;
        return;
    }

    nodeCoords = new MapNodeCoord[count];
    int idx = 0;
    int packIdx = 0;
    int rackIdx = 0;
    int chargeIdx = 0;
    int rackCols = 4;

    float minX = 60.0f;
    float minY = 20.0f;
    float maxX = 1450.0f;
    float maxY = 740.0f;

    LocationNode* loc = graph.getLocationsHead();
    while (loc != nullptr && idx < count) {
        nodeCoords[idx].locationId = loc->id;
        nodeCoords[idx].zoneType = static_cast<int>(loc->type);

        if (loc->type == LOC_PACKING) {
            nodeCoords[idx].x = 120.0f;
            nodeCoords[idx].y = 170.0f + static_cast<float>(packIdx) * 280.0f;
            ++packIdx;
        } else if (loc->type == LOC_RACK) {
            int row = rackIdx / rackCols;
            int col = rackIdx % rackCols;
            float stagger = (col % 2 == 1) ? 65.0f : 0.0f;
            nodeCoords[idx].x = 380.0f + static_cast<float>(col) * 245.0f;
            nodeCoords[idx].y = 125.0f + static_cast<float>(row) * 215.0f + stagger;
            ++rackIdx;
        } else {
            nodeCoords[idx].x = 1420.0f;
            nodeCoords[idx].y = 190.0f + static_cast<float>(chargeIdx) * 300.0f;
            ++chargeIdx;
        }

        if (loc->type == LOC_CHARGING && nodeCoords[idx].x + 580.0f > maxX) {
            maxX = nodeCoords[idx].x + 580.0f;
        } else if (nodeCoords[idx].x + 150.0f > maxX) {
            maxX = nodeCoords[idx].x + 150.0f;
        }
        if (nodeCoords[idx].y + 130.0f > maxY) {
            maxY = nodeCoords[idx].y + 130.0f;
        }

        ++idx;
        loc = loc->next;
    }

    nodeCoordCount = idx;
    worldMinX = minX - 60.0f;
    worldMinY = minY - 10.0f;
    worldMaxX = maxX;
    worldMaxY = maxY;
}

bool Visualizer::findNodeScreenPos(const string& locId, float& outX, float& outY) const {
    for (int i = 0; i < nodeCoordCount; ++i) {
        if (nodeCoords[i].locationId == locId) {
            outX = nodeCoords[i].x;
            outY = nodeCoords[i].y;
            return true;
        }
    }
    return false;
}

void Visualizer::fitCameraToWorld() {
    float spanW = worldMaxX - worldMinX;
    float spanH = worldMaxY - worldMinY;
    if (spanW < 100.0f) spanW = 100.0f;
    if (spanH < 100.0f) spanH = 100.0f;

    float zx = mapViewportRect.width / spanW;
    float zy = mapViewportRect.height / spanH;
    zoomLevel = (zx < zy) ? zx : zy;
    if (zoomLevel < 0.35f) {
        zoomLevel = 0.35f;
    } else if (zoomLevel > 1.25f) {
        zoomLevel = 1.25f;
    }

    camCenter.x = (worldMinX + worldMaxX) * 0.5f;
    camCenter.y = (worldMinY + worldMaxY) * 0.5f;
    applyMapView();
}

void Visualizer::clampCamera() {
    float viewW = mapViewportRect.width / zoomLevel;
    float viewH = mapViewportRect.height / zoomLevel;
    float totalW = (worldMaxX - worldMinX) + 80.0f;
    float totalH = (worldMaxY - worldMinY) + 80.0f;
    float padMinX = worldMinX - 40.0f;
    float padMinY = worldMinY - 40.0f;
    float padMaxX = worldMaxX + 40.0f;
    float padMaxY = worldMaxY + 40.0f;

    if (viewW >= totalW) {
        camCenter.x = (padMinX + padMaxX) * 0.5f;
    } else {
        float minC = padMinX + viewW * 0.5f;
        float maxC = padMaxX - viewW * 0.5f;
        if (camCenter.x < minC) camCenter.x = minC;
        if (camCenter.x > maxC) camCenter.x = maxC;
    }

    if (viewH >= totalH) {
        camCenter.y = (padMinY + padMaxY) * 0.5f;
    } else {
        float minC = padMinY + viewH * 0.5f;
        float maxC = padMaxY - viewH * 0.5f;
        if (camCenter.y < minC) camCenter.y = minC;
        if (camCenter.y > maxC) camCenter.y = maxC;
    }
}

void Visualizer::applyMapView() {
    clampCamera();
    sf::Vector2u winSz = window.getSize();
    float w = (winSz.x > 0) ? static_cast<float>(winSz.x) : 1400.0f;
    float h = (winSz.y > 0) ? static_cast<float>(winSz.y) : 800.0f;

    mapView.setViewport(sf::FloatRect(mapViewportRect.left / w, mapViewportRect.top / h,
                                      mapViewportRect.width / w, mapViewportRect.height / h));
    mapView.setSize(mapViewportRect.width / zoomLevel, mapViewportRect.height / zoomLevel);
    mapView.setCenter(camCenter);
}

sf::FloatRect Visualizer::getVertThumbRect() const {
    float viewH = mapViewportRect.height / zoomLevel;
    float totalH = (worldMaxY - worldMinY) + 80.0f;
    if (totalH <= viewH) {
        return vertScrollTrack;
    }
    float thumbH = vertScrollTrack.height * (viewH / totalH);
    if (thumbH < 34.0f) thumbH = 34.0f;

    float minC = (worldMinY - 40.0f) + viewH * 0.5f;
    float maxC = (worldMaxY + 40.0f) - viewH * 0.5f;
    float frac = (maxC > minC) ? ((camCenter.y - minC) / (maxC - minC)) : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    float thumbY = vertScrollTrack.top + frac * (vertScrollTrack.height - thumbH);
    return sf::FloatRect(vertScrollTrack.left + 1.0f, thumbY, vertScrollTrack.width - 2.0f, thumbH);
}

sf::FloatRect Visualizer::getHorizThumbRect() const {
    float viewW = mapViewportRect.width / zoomLevel;
    float totalW = (worldMaxX - worldMinX) + 80.0f;
    if (totalW <= viewW) {
        return horizScrollTrack;
    }
    float thumbW = horizScrollTrack.width * (viewW / totalW);
    if (thumbW < 40.0f) thumbW = 40.0f;

    float minC = (worldMinX - 40.0f) + viewW * 0.5f;
    float maxC = (worldMaxX + 40.0f) - viewW * 0.5f;
    float frac = (maxC > minC) ? ((camCenter.x - minC) / (maxC - minC)) : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    float thumbX = horizScrollTrack.left + frac * (horizScrollTrack.width - thumbW);
    return sf::FloatRect(thumbX, horizScrollTrack.top + 1.0f, thumbW, horizScrollTrack.height - 2.0f);
}

void Visualizer::drawBox(const sf::FloatRect& rect, sf::Color fill, sf::Color outline, float thickness) {
    sf::RectangleShape r(sf::Vector2f(rect.width, rect.height));
    r.setPosition(rect.left, rect.top);
    r.setFillColor(fill);
    r.setOutlineColor(outline);
    r.setOutlineThickness(thickness);
    window.draw(r);
}

void Visualizer::drawElevatedCard(const sf::FloatRect& rect, sf::Color accentColor, bool isHighlighted) {
    if (isHighlighted) {
        float pads[3] = { 6.0f, 4.0f, 2.0f };
        sf::Uint8 alphas[3] = { 22, 38, 60 };
        for (int i = 0; i < 3; ++i) {
            float p = pads[i];
            sf::FloatRect glow(rect.left - p, rect.top - p, rect.width + 2.0f * p, rect.height + 2.0f * p);
            sf::Color gc(accentColor.r, accentColor.g, accentColor.b, alphas[i]);
            drawBox(glow, gc, sf::Color(0, 0, 0, 0), 0.0f);
        }
        drawBox(rect, COL_WHITE, accentColor, 1.6f);
    } else {
        drawBox(sf::FloatRect(rect.left - 1.0f, rect.top + 3.0f, rect.width + 3.0f, rect.height + 2.0f),
                sf::Color(15, 23, 42, 12), sf::Color(0, 0, 0, 0), 0.0f);
        drawBox(sf::FloatRect(rect.left, rect.top + 1.5f, rect.width + 1.5f, rect.height + 1.5f),
                sf::Color(15, 23, 42, 20), sf::Color(0, 0, 0, 0), 0.0f);
        drawBox(rect, COL_WHITE, sf::Color(203, 213, 225), 1.2f);
    }

    // Crisp 4 px colored left accent strip
    drawBox(sf::FloatRect(rect.left, rect.top, 4.0f, rect.height), accentColor, accentColor, 0.0f);
}

void Visualizer::drawPillBadge(const string& str, float x, float y, float h, sf::Color fill,
                               sf::Color border, sf::Color txtCol, unsigned int fontSize, bool rightAlign) {
    float bw = 18.0f + static_cast<float>(str.length()) * static_cast<float>(fontSize) * 0.56f;
    if (fontLoaded) {
        sf::Text measure(str, font, fontSize);
        measure.setStyle(sf::Text::Bold);
        bw = measure.getLocalBounds().width + 16.0f;
    }
    if (bw < 34.0f) {
        bw = 34.0f;
    }
    float bx = rightAlign ? (x - bw) : x;
    sf::FloatRect pill(bx, y, bw, h);
    drawBox(pill, fill, border, 1.0f);
    drawTextCenter(str, pill, fontSize, txtCol, true);
}

void Visualizer::drawTextLeft(const string& str, float x, float y, unsigned int size, sf::Color col, bool bold) {
    if (!fontLoaded) return;
    sf::Text t(str, font, size);
    t.setFillColor(col);
    if (bold) t.setStyle(sf::Text::Bold);
    t.setPosition(floor(x), floor(y));
    window.draw(t);
}

void Visualizer::drawTextRight(const string& str, float rightX, float y, unsigned int size, sf::Color col, bool bold) {
    if (!fontLoaded) return;
    sf::Text t(str, font, size);
    t.setFillColor(col);
    if (bold) t.setStyle(sf::Text::Bold);
    sf::FloatRect b = t.getLocalBounds();
    t.setPosition(floor(rightX - b.width - b.left), floor(y));
    window.draw(t);
}

void Visualizer::drawTextCenter(const string& str, const sf::FloatRect& rect, unsigned int size, sf::Color col, bool bold) {
    if (!fontLoaded) return;
    sf::Text t(str, font, size);
    t.setFillColor(col);
    if (bold) t.setStyle(sf::Text::Bold);
    sf::FloatRect b = t.getLocalBounds();
    float x = rect.left + (rect.width - b.width) * 0.5f - b.left;
    float y = rect.top + (rect.height - b.height) * 0.5f - b.top;
    t.setPosition(floor(x), floor(y));
    window.draw(t);
}

void Visualizer::drawThickLine(sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color col) {
    sf::Vector2f d = b - a;
    float len = sqrt(d.x * d.x + d.y * d.y);
    if (len < 0.5f) return;
    sf::RectangleShape line(sf::Vector2f(len, thickness));
    line.setOrigin(0.0f, thickness * 0.5f);
    line.setPosition(a);
    line.setRotation(atan2(d.y, d.x) * 180.0f / 3.14159265f);
    line.setFillColor(col);
    window.draw(line);
}

void Visualizer::drawDashedBlockedLine(sf::Vector2f a, sf::Vector2f b, sf::Color col) {
    sf::Vector2f d = b - a;
    float len = sqrt(d.x * d.x + d.y * d.y);
    if (len < 1.0f) return;
    sf::Vector2f unit(d.x / len, d.y / len);
    float step = 14.0f;
    float dash = 8.0f;
    for (float s = 0.0f; s < len; s += step) {
        float endS = s + dash;
        if (endS > len) endS = len;
        sf::Vector2f p1(a.x + unit.x * s, a.y + unit.y * s);
        sf::Vector2f p2(a.x + unit.x * endS, a.y + unit.y * endS);
        drawThickLine(p1, p2, 2.8f, col);
    }
}

bool Visualizer::computeEdgeCurve(const string& id1, const string& id2,
                                  sf::Vector2f p1, sf::Vector2f p2,
                                  sf::Vector2f& outCtrl, sf::Vector2f& outMid) const {
    bool swapped = (id2 < id1);
    sf::Vector2f a = swapped ? p2 : p1;
    sf::Vector2f b = swapped ? p1 : p2;

    float minDist = 99999.0f;
    for (int k = 0; k < nodeCoordCount; ++k) {
        if (nodeCoords[k].locationId == id1 || nodeCoords[k].locationId == id2) {
            continue;
        }
        float d = distPointToSegment(sf::Vector2f(nodeCoords[k].x, nodeCoords[k].y), a, b);
        if (d < minDist) {
            minDist = d;
        }
    }

    if (minDist >= 38.0f) {
        outCtrl = (p1 + p2) * 0.5f;
        outMid = outCtrl;
        return false;
    }

    sf::Vector2f vec = b - a;
    float len = sqrt(vec.x * vec.x + vec.y * vec.y);
    if (len < 1.0f) {
        outCtrl = (p1 + p2) * 0.5f;
        outMid = outCtrl;
        return false;
    }

    sf::Vector2f n(-vec.y / len, vec.x / len);
    sf::Vector2f straightMid = (a + b) * 0.5f;
    float bestScore = -99999.0f;
    sf::Vector2f bestCtrl = straightMid;

    float mags[2] = { 125.0f, 180.0f };
    float signs[2] = { 1.0f, -1.0f };
    for (int m = 0; m < 2; ++m) {
        for (int s = 0; s < 2; ++s) {
            sf::Vector2f candCtrl = straightMid + n * (mags[m] * signs[s]);
            float score = scoreCurveClearance(a, candCtrl, b, id1, id2, nodeCoords, nodeCoordCount);
            if (score > bestScore) {
                bestScore = score;
                bestCtrl = candCtrl;
            }
        }
        // Keep a moderate curve whenever it already clears all other nodes cleanly
        if (bestScore >= 52.0f) {
            break;
        }
    }

    outCtrl = bestCtrl;
    outMid = evalQuadBezier(p1, outCtrl, p2, 0.5f);
    return true;
}

sf::Vector2f Visualizer::drawEdgeBezier(sf::Vector2f p1, sf::Vector2f ctrl, sf::Vector2f p2,
                                        bool isCurved, float thickness, sf::Color col, float maxT) {
    if (maxT <= 0.0f) {
        return p1;
    }
    if (maxT > 1.0f) {
        maxT = 1.0f;
    }
    if (!isCurved) {
        sf::Vector2f tip(p1.x + (p2.x - p1.x) * maxT, p1.y + (p2.y - p1.y) * maxT);
        drawThickLine(p1, tip, thickness, col);
        return tip;
    }

    const int segs = 14;
    sf::Vector2f prev = p1;
    for (int i = 1; i <= segs; ++i) {
        float t = (static_cast<float>(i) / static_cast<float>(segs)) * maxT;
        sf::Vector2f cur = evalQuadBezier(p1, ctrl, p2, t);
        drawThickLine(prev, cur, thickness, col);
        if (i < segs) {
            sf::CircleShape cap(thickness * 0.5f);
            cap.setOrigin(thickness * 0.5f, thickness * 0.5f);
            cap.setPosition(cur);
            cap.setFillColor(col);
            window.draw(cap);
        }
        prev = cur;
    }
    return prev;
}

void Visualizer::drawDashedEdgeBezier(sf::Vector2f p1, sf::Vector2f ctrl, sf::Vector2f p2,
                                      bool isCurved, sf::Color col) {
    if (!isCurved) {
        drawDashedBlockedLine(p1, p2, col);
        return;
    }
    const int dashes = 14;
    for (int i = 0; i < dashes; ++i) {
        float t0 = static_cast<float>(i) / static_cast<float>(dashes);
        float t1 = (static_cast<float>(i) + 0.58f) / static_cast<float>(dashes);
        sf::Vector2f a = evalQuadBezier(p1, ctrl, p2, t0);
        sf::Vector2f b = evalQuadBezier(p1, ctrl, p2, t1);
        drawThickLine(a, b, 2.8f, col);
    }
}

void Visualizer::drawHamburgerIcon(float x, float y, float w, float h, sf::Color col) {
    float barH = 3.0f;
    float gap = (h - 3.0f * barH) * 0.5f;
    for (int i = 0; i < 3; ++i) {
        sf::RectangleShape bar(sf::Vector2f(w, barH));
        bar.setPosition(x, y + static_cast<float>(i) * (barH + gap));
        bar.setFillColor(col);
        window.draw(bar);
    }
}

void Visualizer::drawRobotShape(int robotType, sf::Vector2f center, float size, sf::Color fill, sf::Color outline) {
    if (robotType == TYPE_PICKER) {
        sf::CircleShape c(size);
        c.setOrigin(size, size);
        c.setPosition(center);
        c.setFillColor(fill);
        c.setOutlineColor(outline);
        c.setOutlineThickness(2.2f);
        window.draw(c);
    } else if (robotType == TYPE_CARRIER) {
        sf::RectangleShape diamond(sf::Vector2f(size * 1.65f, size * 1.65f));
        diamond.setOrigin(size * 0.825f, size * 0.825f);
        diamond.setPosition(center);
        diamond.setRotation(45.0f);
        diamond.setFillColor(fill);
        diamond.setOutlineColor(outline);
        diamond.setOutlineThickness(2.2f);
        window.draw(diamond);
    } else {
        sf::CircleShape hex(size * 1.15f, 6);
        hex.setOrigin(size * 1.15f, size * 1.15f);
        hex.setPosition(center);
        hex.setFillColor(fill);
        hex.setOutlineColor(outline);
        hex.setOutlineThickness(2.5f);
        window.draw(hex);
    }
}

void Visualizer::drawRobotMiniBar(sf::Vector2f center, float width, double batteryPct) {
    float pct = static_cast<float>(batteryPct / 100.0);
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    sf::Color barCol = COL_PACK_GREEN;
    if (batteryPct < 20.0) {
        barCol = COL_EDGE_BLOCKED;
    } else if (batteryPct < 50.0) {
        barCol = COL_CHARGE_AMBER;
    }

    float leftX = center.x - width * 0.5f;
    float topY = center.y - 28.0f;
    drawBox(sf::FloatRect(leftX, topY, width, 6.0f), COL_WHITE, COL_BORDER, 1.0f);
    if (pct > 0.0f) {
        drawBox(sf::FloatRect(leftX + 1.0f, topY + 1.0f, (width - 2.0f) * pct, 4.0f), barCol, barCol, 0.0f);
    }
}

void Visualizer::startPathAnimation(const RouteResult& route, bool isBfs) {
    pathAnimRoute = route;
    pathIsBfsHighlight = isBfs;
    if (route.reachable && route.pathLength > 0) {
        pathAnimActive = true;
        if (animationsEnabled) {
            pathAnimEdgeProgress = 0.0f;
        } else {
            pathAnimEdgeProgress = (route.pathLength > 1) ? static_cast<float>(route.pathLength - 1) : 0.0f;
        }
    } else {
        pathAnimActive = false;
        pathAnimEdgeProgress = 0.0f;
    }
}

bool Visualizer::startTripAnimation(WarehouseSystem& sys, Order* order) {
    if (order == nullptr || order->activePlan == nullptr) {
        setStatus("Select an assigned order with an active picking plan first.", true);
        playUiSound(2);
        return false;
    }
    Trip* trip = order->activePlan->getNextUnexecutedTrip();
    if (trip == nullptr) {
        setStatus("Order " + order->orderId + " has no remaining unexecuted trips.", true);
        playUiSound(2);
        return false;
    }
    Robot* robot = sys.getFleet().findRobot(order->activePlan->robotId);
    if (robot == nullptr) {
        setStatus("Assigned robot not found.", true);
        playUiSound(2);
        return false;
    }

    // Validate open routes and battery before starting animation
    for (TripStop* s = trip->stopsHead; s != nullptr; s = s->next) {
        if (!s->approachRoute.reachable || s->approachRoute.pathLength <= 0 || s->approachRoute.pathIds == nullptr) {
            setStatus("Trip approach route invalid! Click Recalc first.", true);
            playUiSound(2);
            return false;
        }
        for (int k = 0; k + 1 < s->approachRoute.pathLength; ++k) {
            if (!sys.getGraph().isPathwayOpen(s->approachRoute.pathIds[k], s->approachRoute.pathIds[k + 1])) {
                setStatus("Path blocked on trip! Click Recalc or Cancel.", true);
                playUiSound(2);
                return false;
            }
        }
    }
    if (!trip->returnRoute.reachable || trip->returnRoute.pathLength <= 0 || trip->returnRoute.pathIds == nullptr) {
        setStatus("Trip return route invalid! Click Recalc first.", true);
        playUiSound(2);
        return false;
    }
    for (int k = 0; k + 1 < trip->returnRoute.pathLength; ++k) {
        if (!sys.getGraph().isPathwayOpen(trip->returnRoute.pathIds[k], trip->returnRoute.pathIds[k + 1])) {
            setStatus("Return path blocked on trip! Click Recalc or Cancel.", true);
            playUiSound(2);
            return false;
        }
    }
    if (robot->getBatteryLevel() + 1e-9 < trip->estimatedBattery + 10.0) {
        setStatus("Battery too low for trip + 10% safety reserve.", true);
        playUiSound(2);
        return false;
    }

    clearTripWaypoints();
    float sx = 0.0f, sy = 0.0f;
    if (!findNodeScreenPos(trip->startLocationId, sx, sy)) {
        setStatus("Start location coordinate missing.", true);
        return false;
    }

    TripAnimWaypoint* tail = new TripAnimWaypoint(trip->startLocationId, sx, sy);
    tripWaypointsHead = tail;

    double runningCargo = 0.0;
    int totalDist = 0;

    TripStop* stop = trip->stopsHead;
    while (stop != nullptr) {
        if (stop->approachRoute.pathLength <= 1) {
            TripAnimWaypoint* wp = new TripAnimWaypoint(stop->rackLocationId, tail->x, tail->y);
            wp->isRackStop = true;
            wp->rackId = stop->rackId;
            wp->productId = stop->productId;
            wp->pickQuantity = stop->quantity;
            wp->cargoWeightDelta = static_cast<double>(stop->quantity) * stop->unitWeight;
            runningCargo += wp->cargoWeightDelta;
            tail->next = wp;
            tail = wp;
        } else {
            for (int k = 1; k < stop->approachRoute.pathLength; ++k) {
                const string& prevLoc = stop->approachRoute.pathIds[k - 1];
                const string& currLoc = stop->approachRoute.pathIds[k];
                float nx = 0.0f, ny = 0.0f;
                findNodeScreenPos(currLoc, nx, ny);
                int edgeDist = getDirectEdgeDistance(sys.getGraph(), prevLoc, currLoc);
                double legCost = robot->calculateLegBatteryConsumption(edgeDist, runningCargo);

                TripAnimWaypoint* wp = new TripAnimWaypoint(currLoc, nx, ny);
                wp->legDistance = edgeDist;
                wp->legBatteryCost = legCost;
                totalDist += edgeDist;

                if (k == stop->approachRoute.pathLength - 1) {
                    wp->isRackStop = true;
                    wp->rackId = stop->rackId;
                    wp->productId = stop->productId;
                    wp->pickQuantity = stop->quantity;
                    wp->cargoWeightDelta = static_cast<double>(stop->quantity) * stop->unitWeight;
                    runningCargo += wp->cargoWeightDelta;
                }
                tail->next = wp;
                tail = wp;
            }
        }
        stop = stop->next;
    }

    if (trip->returnRoute.pathLength <= 1) {
        TripAnimWaypoint* wp = new TripAnimWaypoint(trip->packingStationId, tail->x, tail->y);
        wp->isPackingStop = true;
        tail->next = wp;
        tail = wp;
    } else {
        for (int k = 1; k < trip->returnRoute.pathLength; ++k) {
            const string& prevLoc = trip->returnRoute.pathIds[k - 1];
            const string& currLoc = trip->returnRoute.pathIds[k];
            float nx = 0.0f, ny = 0.0f;
            findNodeScreenPos(currLoc, nx, ny);
            int edgeDist = getDirectEdgeDistance(sys.getGraph(), prevLoc, currLoc);
            double legCost = robot->calculateLegBatteryConsumption(edgeDist, runningCargo);

            TripAnimWaypoint* wp = new TripAnimWaypoint(currLoc, nx, ny);
            wp->legDistance = edgeDist;
            wp->legBatteryCost = legCost;
            totalDist += edgeDist;
            if (k == trip->returnRoute.pathLength - 1) {
                wp->isPackingStop = true;
            }
            tail->next = wp;
            tail = wp;
        }
    }

    tripAnimActive = true;
    tripAnimOrder = order;
    tripAnimRobotId = robot->getId();
    tripCurrWaypoint = tripWaypointsHead;
    tripEdgeT = 0.0f;
    tripPauseTimer = 0.0f;
    tripRobotPos = sf::Vector2f(sx, sy);
    tripAnimBattery = robot->getBatteryLevel();
    tripAnimCargo = 0.0;
    tripAnimMaxCap = robot->getMaxCapacity();
    tripAnimTotalDist = totalDist;
    tripAnimDoneDist = 0;

    if (!animationsEnabled || speedMode == 2) {
        finishTripExecutionNow(sys);
        return true;
    }

    if (tripCurrWaypoint != nullptr && tripCurrWaypoint->next == nullptr) {
        finishTripExecutionNow(sys);
    } else {
        setStatus("Animating Trip #" + to_string(trip->tripNumber) + " for " + order->orderId + "...");
    }
    return true;
}

void Visualizer::finishTripExecutionNow(WarehouseSystem& sys) {
    if (!tripAnimActive || tripAnimOrder == nullptr) {
        return;
    }
    Trip* trip = tripAnimOrder->activePlan ? tripAnimOrder->activePlan->getNextUnexecutedTrip() : nullptr;
    string packLoc = (trip != nullptr) ? trip->packingStationId : "";
    string ordId = tripAnimOrder->orderId;

    bool ok = PickingPlanner::executeNextTrip(tripAnimOrder, sys.getGraph(), sys.getInventory(), sys.getFleet());
    float px = 0.0f, py = 0.0f;
    if (ok && animationsEnabled && findNodeScreenPos(packLoc, px, py)) {
        addFloatingPopup("Delivered!", px, py - 24.0f, COL_PACK_GREEN, 1.8f);
        addFlashLocation(packLoc, COL_PACK_GREEN, "DELIVERED " + ordId);
    }

    tripAnimActive = false;
    tripAnimOrder = nullptr;
    tripAnimRobotId = "";
    clearTripWaypoints();

    if (ok) {
        setStatus("Trip delivered for " + ordId + ".");
        playUiSound(1);
    } else {
        setStatus("Trip execution validation failed.", true);
        playUiSound(2);
    }
}

void Visualizer::advanceTripAnimation(WarehouseSystem& sys, float dt) {
    if (!tripAnimActive || tripCurrWaypoint == nullptr) {
        return;
    }
    if (!animationsEnabled || speedMode == 2) {
        finishTripExecutionNow(sys);
        return;
    }

    float mult = getSpeedMultiplier();

    if (tripPauseTimer > 0.0f) {
        tripPauseTimer -= dt * mult;
        if (tripPauseTimer <= 0.0f) {
            tripPauseTimer = 0.0f;
            if (tripCurrWaypoint->isPackingStop || tripCurrWaypoint->next == nullptr) {
                finishTripExecutionNow(sys);
            }
        }
        return;
    }

    TripAnimWaypoint* nextWp = tripCurrWaypoint->next;
    if (nextWp == nullptr) {
        finishTripExecutionNow(sys);
        return;
    }

    float segDuration = 0.25f;
    if (nextWp->legDistance > 0) {
        segDuration = 0.30f + static_cast<float>(nextWp->legDistance) * 0.09f;
    }
    double prevEdgeT = static_cast<double>(tripEdgeT);
    tripEdgeT += (dt * mult) / segDuration;
    if (tripEdgeT >= 1.0f) {
        tripEdgeT = 1.0f;
    }

    double deltaT = static_cast<double>(tripEdgeT) - prevEdgeT;
    tripAnimBattery -= nextWp->legBatteryCost * deltaT;
    if (tripAnimBattery < 0.0) {
        tripAnimBattery = 0.0;
    }

    sf::Vector2f p1(tripCurrWaypoint->x, tripCurrWaypoint->y);
    sf::Vector2f p2(nextWp->x, nextWp->y);
    sf::Vector2f ctrl, mid;
    if (computeEdgeCurve(tripCurrWaypoint->locationId, nextWp->locationId, p1, p2, ctrl, mid)) {
        tripRobotPos = evalQuadBezier(p1, ctrl, p2, tripEdgeT);
    } else {
        tripRobotPos.x = p1.x + (p2.x - p1.x) * tripEdgeT;
        tripRobotPos.y = p1.y + (p2.y - p1.y) * tripEdgeT;
    }

    if (tripEdgeT >= 1.0f) {
        tripCurrWaypoint = nextWp;
        tripEdgeT = 0.0f;
        tripAnimDoneDist += nextWp->legDistance;

        if (nextWp->isRackStop) {
            tripAnimCargo += nextWp->cargoWeightDelta;
            string pop = "Picked +" + to_string(nextWp->pickQuantity) + " " + nextWp->productId;
            addFloatingPopup(pop, nextWp->x, nextWp->y - 26.0f, COL_ROUTE_INDIGO, 1.5f);
            addFlashLocation(nextWp->locationId, COL_ROUTE_INDIGO, nextWp->rackId);
            tripPauseTimer = 0.50f;
        } else if (nextWp->isPackingStop) {
            finishTripExecutionNow(sys);
        }
    }
}

void Visualizer::renderTopBar(WarehouseSystem& sys) {
    // Pure crisp white top header bar with subtle slate bottom divider (matching Fleet UI)
    drawBox(sf::FloatRect(0.0f, 0.0f, 1400.0f, 56.0f), COL_WHITE, COL_BORDER, 1.5f);

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    // Far-left 3-bar hamburger menu button
    sf::FloatRect hamBtn(12.0f, 10.0f, 40.0f, 36.0f);
    sf::Color hamFill = hamburgerOpen ? COL_BTN_DARK : (hamBtn.contains(mf) ? COL_BTN_SOFT_HOV : COL_BTN_SOFT);
    sf::Color hamBars = hamburgerOpen ? COL_TEXT_LIGHT : COL_TEXT_DARK;
    drawBox(hamBtn, hamFill, hamburgerOpen ? COL_BTN_DARK : COL_BORDER, 1.2f);
    drawHamburgerIcon(20.0f, 19.0f, 24.0f, 18.0f, hamBars);
    registerRegion(hamBtn, VA_TOGGLE_MENU);

    drawTextLeft("Fleet & Warehouse", 64.0f, 16.0f, 17, COL_TEXT_DARK, true);

    // Soft indigo status pill badge next to header title
    string connTxt = to_string(sys.getFleet().getRobotCount()) + " Units Connected";
    sf::FloatRect connBadge(230.0f, 14.0f, 134.0f, 28.0f);
    drawBox(connBadge, COL_SEL_ROW, sf::Color(199, 210, 254), 1.0f);
    drawTextCenter(connTxt, connBadge, 11, COL_RACK_BORDER, true);

    string spdLabel = "Speed: 1x";
    if (!animationsEnabled) spdLabel = "Anim: OFF";
    else if (speedMode == 1) spdLabel = "Speed: 2x";
    else if (speedMode == 2) spdLabel = "Speed: Skip";

    // Core 8 live demo controls styled as crisp light pills + Obsidian/Emerald CTAs
    const int btnCount = 8;
    string labels[btnCount] = {
        "BFS", "Dijkstra", "Plan Order", "Exec Trip",
        spdLabel, "Charge", "Finish Chg", "Undo"
    };
    int codes[btnCount] = {
        VA_BFS, VA_DIJKSTRA, VA_PLAN_ORDER, VA_EXEC_TRIP,
        VA_SPEED_TOGGLE, VA_CHARGE_ROBOT, VA_FINISH_CHARGE, VA_UNDO_TOP
    };
    float widths[btnCount] = {
        72.0f, 92.0f, 110.0f, 104.0f,
        112.0f, 88.0f, 108.0f, 78.0f
    };

    float x = 552.0f;
    for (int i = 0; i < btnCount; ++i) {
        sf::FloatRect b(x, 11.0f, widths[i], 34.0f);
        bool hovered = b.contains(mf);
        sf::Color fill = COL_BTN_SOFT;
        sf::Color out = COL_BORDER;
        sf::Color txt = COL_TEXT_DARK;

        if (codes[i] == VA_EXEC_TRIP) {
            fill = hovered ? COL_PACK_BORDER : COL_PACK_GREEN;
            out = COL_PACK_BORDER;
            txt = COL_TEXT_LIGHT;
        } else if (codes[i] == VA_PLAN_ORDER) {
            fill = hovered ? COL_BTN_DARK_HOV : COL_BTN_DARK;
            out = COL_BTN_DARK;
            txt = COL_TEXT_LIGHT;
        } else if (codes[i] == VA_SPEED_TOGGLE && !animationsEnabled) {
            fill = hovered ? COL_BTN_SOFT_HOV : sf::Color(226, 232, 240);
            out = sf::Color(148, 163, 184);
            txt = sf::Color(71, 85, 105);
        } else if (hovered) {
            fill = COL_BTN_SOFT_HOV;
            out = COL_ACCENT_INDIGO;
        }

        drawBox(b, fill, out, 1.2f);
        drawTextCenter(labels[i], b, 13, txt, true);
        registerRegion(b, codes[i]);
        x += widths[i] + 10.0f;
    }
}

void Visualizer::renderMapCanvas(WarehouseSystem& sys) {
    drawBox(sf::FloatRect(12.0f, 66.0f, 932.0f, 672.0f), COL_MAP_BG, COL_BORDER, 1.5f);

    WarehouseGraph& g = sys.getGraph();
    if (g.getLocationCount() != nodeCoordCount) {
        rebuildNodeLayout(g);
        clampCamera();
    }

    applyMapView();
    window.setView(mapView);

    // Subtle cool-slate reference grid on crisp white canvas
    for (float gx = 0.0f; gx <= worldMaxX + 200.0f; gx += 120.0f) {
        drawThickLine(sf::Vector2f(gx, -40.0f), sf::Vector2f(gx, worldMaxY + 120.0f), 1.0f, COL_MAP_GRID);
    }
    for (float gy = 0.0f; gy <= worldMaxY + 120.0f; gy += 120.0f) {
        drawThickLine(sf::Vector2f(-60.0f, gy), sf::Vector2f(worldMaxX + 200.0f, gy), 1.0f, COL_MAP_GRID);
    }

    // Zone labels cleanly above expanded zone columns
    drawTextLeft("PACKING ZONE", 68.0f, 38.0f, 16, COL_PACK_GREEN, true);
    drawTextLeft("STORAGE RACK ZONE", 380.0f, 38.0f, 16, COL_RACK_BORDER, true);
    drawTextLeft("CHARGING ZONE & FIFO QUEUES", 1390.0f, 38.0f, 16, COL_CHARGE_BORDER, true);

    const int MAX_EDGE_LABELS = 128;
    sf::Vector2f labelPts[MAX_EDGE_LABELS];
    int labelPtCount = 0;

    // 1. Draw OPEN and BLOCKED pathways (curving automatically around obstructing nodes)
    LocationNode* loc = g.getLocationsHead();
    while (loc != nullptr) {
        PathwayEdge* edge = loc->edgesHead;
        while (edge != nullptr) {
            if (loc->id < edge->neighborId) {
                float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                if (findNodeScreenPos(loc->id, x1, y1) && findNodeScreenPos(edge->neighborId, x2, y2)) {
                    sf::Vector2f p1(x1, y1);
                    sf::Vector2f p2(x2, y2);
                    sf::Vector2f ctrl;
                    sf::Vector2f mid;
                    bool isCurved = computeEdgeCurve(loc->id, edge->neighborId, p1, p2, ctrl, mid);

                    bool hasFlash = false;
                    sf::Color flashCol = COL_ROUTE_INDIGO;
                    for (VisualFlash* f = flashesHead; f != nullptr; f = f->next) {
                        if (f->isEdgeFlash &&
                            ((f->id1 == loc->id && f->id2 == edge->neighborId) ||
                             (f->id1 == edge->neighborId && f->id2 == loc->id))) {
                            hasFlash = true;
                            flashCol = f->color;
                            break;
                        }
                    }

                    bool touchesSelected = (!selectedLoc1.empty() && selectedLoc2.empty() &&
                                            (loc->id == selectedLoc1 || edge->neighborId == selectedLoc1));

                    if (!edge->isOpen) {
                        sf::Color blkCol = hasFlash ? flashCol : COL_EDGE_BLOCKED;
                        drawDashedEdgeBezier(p1, ctrl, p2, isCurved, blkCol);
                        drawThickLine(sf::Vector2f(mid.x - 8.0f, mid.y - 8.0f),
                                      sf::Vector2f(mid.x + 8.0f, mid.y + 8.0f), 2.8f, COL_EDGE_BLOCKED);
                        drawThickLine(sf::Vector2f(mid.x - 8.0f, mid.y + 8.0f),
                                      sf::Vector2f(mid.x + 8.0f, mid.y - 8.0f), 2.8f, COL_EDGE_BLOCKED);
                    } else {
                        sf::Color lineCol = COL_EDGE_OPEN;
                        float thick = 2.2f;
                        if (hasFlash) {
                            lineCol = flashCol;
                            thick = 4.5f;
                        } else if (touchesSelected) {
                            lineCol = COL_RACK_BORDER;
                            thick = 3.2f;
                        }
                        drawEdgeBezier(p1, ctrl, p2, isCurved, thick, lineCol, 1.0f);
                    }

                    // Choose curve midpoint for label, shifting along curve only if another pill overlaps it
                    sf::Vector2f lblPos = mid;
                    if (!edge->isOpen) {
                        lblPos.y += 18.0f;
                    } else {
                        float candT[5] = { 0.50f, 0.38f, 0.62f, 0.28f, 0.72f };
                        for (int c = 0; c < 5; ++c) {
                            sf::Vector2f testPt = isCurved
                                ? evalQuadBezier(p1, ctrl, p2, candT[c])
                                : sf::Vector2f(p1.x + (p2.x - p1.x) * candT[c],
                                               p1.y + (p2.y - p1.y) * candT[c]);
                            bool overlaps = false;
                            for (int j = 0; j < labelPtCount; ++j) {
                                if (fabs(labelPts[j].x - testPt.x) < 32.0f &&
                                    fabs(labelPts[j].y - testPt.y) < 22.0f) {
                                    overlaps = true;
                                    break;
                                }
                            }
                            if (!overlaps) {
                                lblPos = testPt;
                                break;
                            }
                        }
                    }
                    if (labelPtCount < MAX_EDGE_LABELS) {
                        labelPts[labelPtCount++] = lblPos;
                    }

                    sf::FloatRect distRect(lblPos.x - 14.0f, lblPos.y - 10.0f, 28.0f, 20.0f);
                    drawBox(distRect, COL_WHITE, edge->isOpen ? COL_BORDER : COL_EDGE_BLOCKED, 1.0f);
                    drawTextCenter(to_string(edge->distance), distRect, 11,
                                   edge->isOpen ? COL_TEXT_DARK : COL_EDGE_BLOCKED, true);
                }
            }
            edge = edge->next;
        }
        loc = loc->next;
    }

    // 2. Pathfinding edge-by-edge highlight (BFS = Mint-Emerald, Dijkstra = Indigo-Violet)
    if (pathAnimActive && pathAnimRoute.reachable && pathAnimRoute.pathLength > 1) {
        int fullEdges = static_cast<int>(floor(pathAnimEdgeProgress));
        float part = pathAnimEdgeProgress - static_cast<float>(fullEdges);
        sf::Color pathCol = pathIsBfsHighlight ? COL_ROUTE_BFS : COL_ROUTE_INDIGO;

        for (int e = 0; e < pathAnimRoute.pathLength - 1; ++e) {
            if (e > fullEdges) {
                break;
            }
            float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
            if (findNodeScreenPos(pathAnimRoute.pathIds[e], x1, y1) &&
                findNodeScreenPos(pathAnimRoute.pathIds[e + 1], x2, y2)) {
                sf::Vector2f p1(x1, y1);
                sf::Vector2f p2(x2, y2);
                sf::Vector2f ctrl, mid;
                bool isCurved = computeEdgeCurve(pathAnimRoute.pathIds[e], pathAnimRoute.pathIds[e + 1],
                                                 p1, p2, ctrl, mid);
                if (e < fullEdges) {
                    drawEdgeBezier(p1, ctrl, p2, isCurved, 5.2f, pathCol, 1.0f);
                } else {
                    sf::Vector2f tip = drawEdgeBezier(p1, ctrl, p2, isCurved, 5.2f, pathCol, part);
                    sf::CircleShape headDot(7.0f);
                    headDot.setOrigin(7.0f, 7.0f);
                    headDot.setPosition(tip);
                    headDot.setFillColor(COL_HEADER_DARK);
                    window.draw(headDot);
                }
            }
        }
    }

    // 3. Draw active picking plan route preview lines (respecting Bezier curves)
    PickingPlan* shownPlan = previewPlan;
    if (shownPlan == nullptr && !selectedOrderId.empty()) {
        Order* ord = sys.getOrderManager().searchOrder(selectedOrderId);
        if (ord != nullptr) {
            shownPlan = ord->activePlan;
        }
    }
    if (shownPlan != nullptr) {
        Trip* t = shownPlan->getNextUnexecutedTrip();
        if (t != nullptr) {
            for (TripStop* s = t->stopsHead; s != nullptr; s = s->next) {
                for (int k = 0; k + 1 < s->approachRoute.pathLength; ++k) {
                    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                    if (findNodeScreenPos(s->approachRoute.pathIds[k], x1, y1) &&
                        findNodeScreenPos(s->approachRoute.pathIds[k + 1], x2, y2)) {
                        sf::Vector2f p1(x1, y1);
                        sf::Vector2f p2(x2, y2);
                        sf::Vector2f ctrl, mid;
                        bool isCurved = computeEdgeCurve(s->approachRoute.pathIds[k],
                                                         s->approachRoute.pathIds[k + 1], p1, p2, ctrl, mid);
                        drawEdgeBezier(p1, ctrl, p2, isCurved, 4.0f, COL_ROUTE_INDIGO, 1.0f);
                    }
                }
            }
            for (int k = 0; k + 1 < t->returnRoute.pathLength; ++k) {
                float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
                if (findNodeScreenPos(t->returnRoute.pathIds[k], x1, y1) &&
                    findNodeScreenPos(t->returnRoute.pathIds[k + 1], x2, y2)) {
                    sf::Vector2f p1(x1, y1);
                    sf::Vector2f p2(x2, y2);
                    sf::Vector2f ctrl, mid;
                    bool isCurved = computeEdgeCurve(t->returnRoute.pathIds[k],
                                                     t->returnRoute.pathIds[k + 1], p1, p2, ctrl, mid);
                    drawEdgeBezier(p1, ctrl, p2, isCurved, 4.0f, COL_PACK_GREEN, 1.0f);
                }
            }
        }
    }

    // 4. Draw location nodes in light slate/indigo/emerald/amber + neighbor highlight rings + pop waves
    for (int i = 0; i < nodeCoordCount; ++i) {
        float x = nodeCoords[i].x;
        float y = nodeCoords[i].y;
        float radius = 25.0f;

        if (!selectedLoc1.empty() && selectedLoc2.empty() && nodeCoords[i].locationId != selectedLoc1) {
            PathwayEdge* adj = findDirectEdgeBetween(g, selectedLoc1, nodeCoords[i].locationId);
            if (adj != nullptr) {
                sf::CircleShape nbrRing(radius + 7.5f);
                nbrRing.setOrigin(radius + 7.5f, radius + 7.5f);
                nbrRing.setPosition(x, y);
                nbrRing.setFillColor(sf::Color(0, 0, 0, 0));
                nbrRing.setOutlineColor(adj->isOpen ? COL_ACCENT_INDIGO : COL_EDGE_BLOCKED);
                nbrRing.setOutlineThickness(2.8f);
                window.draw(nbrRing);
            }
        }

        for (VisualFlash* f = flashesHead; f != nullptr; f = f->next) {
            if (!f->isEdgeFlash && f->id1 == nodeCoords[i].locationId) {
                float pulse = 1.0f;
                if (animationsEnabled) {
                    pulse += 0.25f * sin(elapsedClock * 8.0f);
                }
                sf::CircleShape halo(radius * 1.45f * pulse);
                halo.setOrigin(halo.getRadius(), halo.getRadius());
                halo.setPosition(x, y);
                halo.setFillColor(sf::Color(f->color.r, f->color.g, f->color.b, 55));
                halo.setOutlineColor(f->color);
                halo.setOutlineThickness(2.2f);
                window.draw(halo);
                drawTextCenter(f->label, sf::FloatRect(x - 60.0f, y - 48.0f, 120.0f, 18.0f),
                               11, f->color, true);
            }
        }

        float popBoost = 0.0f;
        float popGlow = 0.0f;
        sf::Color popWaveCol = COL_ROUTE_INDIGO;
        for (NodePopWave* w = popWavesHead; animationsEnabled && w != nullptr; w = w->next) {
            if (w->locationId != nodeCoords[i].locationId) {
                continue;
            }
            if (w->timer < 0.30f) {
                float p = w->timer / 0.30f;
                float b = 0.38f * sin(p * 3.14159265f);
                if (b > popBoost) {
                    popBoost = b;
                    popGlow = 1.0f - p;
                    popWaveCol = w->color;
                }
            }

            float delays[3] = { 0.0f, 0.14f, 0.28f };
            for (int k = 0; k < 3; ++k) {
                float span = w->duration - delays[k];
                if (w->timer < delays[k] || span <= 0.01f) {
                    continue;
                }
                float prog = (w->timer - delays[k]) / span;
                if (prog > 1.0f) {
                    continue;
                }
                float inv = 1.0f - prog;
                float ease = 1.0f - inv * inv * inv;
                float waveR = radius + ease * 78.0f;
                sf::Uint8 ringA = static_cast<sf::Uint8>(245.0f * inv);
                sf::Uint8 fillA = (k == 0) ? static_cast<sf::Uint8>(95.0f * inv * inv) : 0;
                float ringThick = 5.6f - prog * 3.4f;

                sf::CircleShape wave(waveR);
                wave.setOrigin(waveR, waveR);
                wave.setPosition(x, y);
                wave.setFillColor(sf::Color(w->color.r, w->color.g, w->color.b, fillA));
                wave.setOutlineColor(sf::Color(w->color.r, w->color.g, w->color.b, ringA));
                wave.setOutlineThickness(ringThick);
                window.draw(wave);

                if (k == 0 && prog < 0.45f) {
                    sf::Uint8 shineA = static_cast<sf::Uint8>(210.0f * (1.0f - prog / 0.45f));
                    float innerR = waveR - 4.0f;
                    sf::CircleShape shine(innerR);
                    shine.setOrigin(innerR, innerR);
                    shine.setPosition(x, y);
                    shine.setFillColor(sf::Color(0, 0, 0, 0));
                    shine.setOutlineColor(sf::Color(255, 255, 255, shineA));
                    shine.setOutlineThickness(2.2f);
                    window.draw(shine);
                }
            }
        }

        sf::Color fill = COL_RACK_FILL;
        sf::Color border = COL_RACK_BORDER;
        sf::Color txtCol = COL_TEXT_DARK;
        if (nodeCoords[i].zoneType == LOC_PACKING) {
            fill = COL_PACK_GREEN;
            border = COL_PACK_BORDER;
            txtCol = COL_TEXT_LIGHT;
        } else if (nodeCoords[i].zoneType == LOC_CHARGING) {
            fill = COL_CHARGE_AMBER;
            border = COL_CHARGE_BORDER;
            txtCol = COL_TEXT_LIGHT;
        }

        if (popGlow > 0.0f) {
            int mr = static_cast<int>(fill.r) + static_cast<int>((255.0f - static_cast<float>(fill.r)) * popGlow * 0.50f);
            int mg = static_cast<int>(fill.g) + static_cast<int>((255.0f - static_cast<float>(fill.g)) * popGlow * 0.50f);
            int mb = static_cast<int>(fill.b) + static_cast<int>((255.0f - static_cast<float>(fill.b)) * popGlow * 0.50f);
            fill = sf::Color(static_cast<sf::Uint8>(mr), static_cast<sf::Uint8>(mg), static_cast<sf::Uint8>(mb));
        }

        float drawRadius = radius * (1.0f + popBoost);
        bool isLoc1 = (nodeCoords[i].locationId == selectedLoc1);
        bool isLoc2 = (nodeCoords[i].locationId == selectedLoc2);
        sf::CircleShape circle(drawRadius);
        circle.setOrigin(drawRadius, drawRadius);
        circle.setPosition(x, y);
        circle.setFillColor(fill);
        if (popGlow > 0.0f) {
            circle.setOutlineColor(popWaveCol);
            circle.setOutlineThickness(4.8f);
        } else if (isLoc1) {
            circle.setOutlineColor(COL_HEADER_DARK);
            circle.setOutlineThickness(4.4f);
        } else if (isLoc2) {
            circle.setOutlineColor(COL_ACCENT_INDIGO);
            circle.setOutlineThickness(4.4f);
        } else {
            circle.setOutlineColor(border);
            circle.setOutlineThickness(2.2f);
        }
        window.draw(circle);

        unsigned int idFontSz = (popBoost > 0.12f) ? 16 : 14;
        drawTextCenter(nodeCoords[i].locationId,
                       sf::FloatRect(x - drawRadius, y - drawRadius, drawRadius * 2.0f, drawRadius * 2.0f),
                       idFontSz, txtCol, true);

        string rackLbl = getRacksLabelForLocation(g, nodeCoords[i].locationId);
        if (!rackLbl.empty()) {
            float pillW = 14.0f + static_cast<float>(rackLbl.length()) * 7.5f;
            if (pillW < 44.0f) {
                pillW = 44.0f;
            }
            sf::FloatRect rkPill(x - pillW * 0.5f, y + radius + 3.0f, pillW, 18.0f);
            drawBox(rkPill, COL_WHITE, sf::Color(199, 210, 254), 1.2f);
            drawTextCenter(rackLbl, rkPill, 11, sf::Color(55, 48, 163), true);
        }
    }

    // 5. Draw Charging Station Slots & FIFO Waiting Queues
    const ChargingStation* st = sys.getChargingManager().getStationsHead();
    while (st != nullptr) {
        float sx = 0.0f, sy = 0.0f;
        if (findNodeScreenPos(st->locationId, sx, sy)) {
            float baseX = sx + 48.0f;
            float baseY = sy - 22.0f;
            drawTextLeft(st->stationId + " Slots:", baseX, baseY - 21.0f, 13, sf::Color(180, 83, 9), true);

            for (int k = 0; k < st->totalSlots && k < 4; ++k) {
                sf::FloatRect slotBox(baseX + static_cast<float>(k) * 56.0f, baseY, 50.0f, 44.0f);
                bool occ = !st->slots[k].empty();
                sf::Color slotFill = occ ? COL_WHITE : COL_CARD_INNER;
                sf::Color outline = occ ? COL_PACK_GREEN : sf::Color(148, 163, 184);
                drawBox(slotBox, slotFill, outline, occ ? 2.0f : 1.4f);

                if (occ) {
                    if (animationsEnabled) {
                        float pulseR = 14.0f + 3.5f * sin(elapsedClock * 5.0f);
                        sf::CircleShape ring(pulseR);
                        ring.setOrigin(pulseR, pulseR);
                        ring.setPosition(slotBox.left + 25.0f, slotBox.top + 19.0f);
                        ring.setFillColor(sf::Color(16, 185, 129, 45));
                        ring.setOutlineColor(COL_PACK_GREEN);
                        ring.setOutlineThickness(1.8f);
                        window.draw(ring);
                    }

                    drawTextCenter(st->slots[k], sf::FloatRect(slotBox.left, slotBox.top + 4.0f, 50.0f, 22.0f),
                                   11, COL_TEXT_DARK, true);

                    Robot* cr = sys.getFleet().findRobot(st->slots[k]);
                    double baseBat = (cr != nullptr) ? cr->getBatteryLevel() : 50.0;
                    double animFill = animationsEnabled
                        ? (baseBat + (100.0 - baseBat) * (0.5 + 0.5 * sin(elapsedClock * 2.5f)))
                        : baseBat;
                    float fw = static_cast<float>(animFill / 100.0) * 42.0f;
                    drawBox(sf::FloatRect(slotBox.left + 4.0f, slotBox.top + 33.0f, 42.0f, 5.0f),
                            COL_CARD_INNER, COL_BORDER, 0.8f);
                    drawBox(sf::FloatRect(slotBox.left + 4.0f, slotBox.top + 33.0f, fw, 5.0f),
                            COL_PACK_GREEN, COL_PACK_GREEN, 0.0f);
                } else {
                    drawTextCenter("FREE", slotBox, 12, sf::Color(71, 85, 105), true);
                }
            }

            // FIFO Wait Queue lined up beside station slots
            float qStartX = baseX + static_cast<float>(st->totalSlots) * 56.0f + 16.0f;
            drawTextLeft("FIFO Queue:", qStartX, baseY - 21.0f, 13, sf::Color(51, 65, 85), true);
            const ChargingQueueNode* qn = st->waitQueue.getFrontNode();
            int qi = 0;
            while (qn != nullptr && qi < 4) {
                sf::FloatRect qBox(qStartX + static_cast<float>(qi) * 52.0f, baseY + 6.0f, 46.0f, 34.0f);
                drawBox(qBox, COL_CARD_INNER, COL_CHARGE_AMBER, 1.6f);
                drawTextCenter(qn->robotId, qBox, 11, COL_TEXT_DARK, true);
                if (qi == 0) {
                    drawTextCenter("FRONT", sf::FloatRect(qBox.left, qBox.top + 36.0f, 46.0f, 12.0f),
                                   9, COL_ROUTE_INDIGO, true);
                }
                qn = qn->next;
                ++qi;
            }
        }
        st = st->next;
    }

    // 6. Queue-to-slot slide animation
    if (chargeSlideActive) {
        sf::Vector2f curPos = chargeSlideStart + (chargeSlideEnd - chargeSlideStart) * chargeSlideT;
        drawRobotShape(TYPE_CARRIER, curPos, 15.0f, COL_PACK_GREEN, COL_HEADER_DARK);
        drawTextCenter(chargeSlideRobotId, sf::FloatRect(curPos.x - 20.0f, curPos.y - 10.0f, 40.0f, 20.0f),
                       10, COL_TEXT_LIGHT, true);
    }

    // 7. Draw robots with generous horizontal separation when co-located at L01/L12
    int* locTotals = (nodeCoordCount > 0) ? new int[nodeCoordCount] : nullptr;
    int* locSlots = (nodeCoordCount > 0) ? new int[nodeCoordCount] : nullptr;
    for (int i = 0; i < nodeCoordCount; ++i) {
        locTotals[i] = 0;
        locSlots[i] = 0;
    }

    for (RobotListNode* rn = sys.getFleet().getHead(); rn != nullptr; rn = rn->next) {
        Robot* r = rn->robot;
        if (r->getStatus() == ROBOT_CHARGING) continue;
        if (tripAnimActive && r->getId() == tripAnimRobotId) continue;
        for (int k = 0; k < nodeCoordCount; ++k) {
            if (nodeCoords[k].locationId == r->getCurrentLocation()) {
                ++locTotals[k];
                break;
            }
        }
    }

    for (RobotListNode* rn = sys.getFleet().getHead(); rn != nullptr; rn = rn->next) {
        Robot* r = rn->robot;
        if (r->getStatus() == ROBOT_CHARGING) {
            continue;
        }

        sf::Vector2f pos(0.0f, 0.0f);
        double shownBattery = r->getBatteryLevel();
        bool isAnimatingThis = (tripAnimActive && r->getId() == tripAnimRobotId);

        if (isAnimatingThis) {
            pos = tripRobotPos;
            shownBattery = tripAnimBattery;
        } else {
            float rx = 0.0f, ry = 0.0f;
            if (!findNodeScreenPos(r->getCurrentLocation(), rx, ry)) {
                continue;
            }
            int locIdx = 0;
            for (int k = 0; k < nodeCoordCount; ++k) {
                if (nodeCoords[k].locationId == r->getCurrentLocation()) {
                    locIdx = k;
                    break;
                }
            }
            int totalAtLoc = (locTotals != nullptr) ? locTotals[locIdx] : 1;
            int slot = (locSlots != nullptr) ? locSlots[locIdx]++ : 0;
            int col = slot % 3;
            int row = slot / 3;
            int itemsInRow = totalAtLoc - row * 3;
            if (itemsInRow > 3) itemsInRow = 3;
            if (itemsInRow < 1) itemsInRow = 1;

            // 48px spacing keeps shapes (26px) and battery bars (38px) cleanly separated
            float offsetX = (static_cast<float>(col) - static_cast<float>(itemsInRow - 1) * 0.5f) * 48.0f;
            pos.x = rx + offsetX;
            pos.y = ry - 44.0f - static_cast<float>(row) * 42.0f;
        }

        sf::Color fill = COL_PICKER;
        if (r->getType() == TYPE_CARRIER) fill = COL_CARRIER;
        else if (r->getType() == TYPE_HEAVY_DUTY) fill = COL_HEAVY;

        sf::Color outline = COL_HEADER_DARK;
        if (r->getId() == selectedRobotId) outline = COL_CHARGE_AMBER;
        else if (r->getStatus() == ROBOT_UNAVAILABLE) outline = COL_EDGE_BLOCKED;

        drawRobotShape(static_cast<int>(r->getType()), pos, isAnimatingThis ? 17.0f : 13.0f, fill, outline);
        drawRobotMiniBar(pos, 38.0f, shownBattery);
        drawTextCenter(r->getId(), sf::FloatRect(pos.x - 24.0f, pos.y - 11.0f, 48.0f, 22.0f),
                       10, COL_TEXT_LIGHT, true);

        if (isAnimatingThis) {
            ostringstream cargoSS;
            cargoSS << "Cargo: " << fixed << setprecision(1) << tripAnimCargo << "/" << tripAnimMaxCap << "kg";
            sf::FloatRect cBadge(pos.x - 56.0f, pos.y + 20.0f, 112.0f, 18.0f);
            drawBox(cBadge, COL_WHITE, COL_ACCENT_INDIGO, 1.0f);
            drawTextCenter(cargoSS.str(), cBadge, 10, COL_TEXT_DARK, true);
        }
    }

    delete[] locTotals;
    delete[] locSlots;

    // 8. Floating upward status popups
    for (FloatingPopup* p = popupsHead; p != nullptr; p = p->next) {
        float driftY = p->y - (p->timer / p->duration) * 28.0f;
        sf::FloatRect popRect(p->x - 68.0f, driftY - 12.0f, 136.0f, 22.0f);
        drawBox(popRect, COL_WHITE, p->color, 1.5f);
        drawTextCenter(p->text, popRect, 11, p->color, true);
    }

    window.setView(window.getDefaultView());
    renderMapOverlayControls();
}

void Visualizer::renderMapOverlayControls() {
    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    // Crisp White legend pill
    sf::FloatRect legend(20.0f, 74.0f, 578.0f, 26.0f);
    drawBox(legend, COL_CARD_INNER, COL_BORDER, 1.2f);
    drawTextLeft("PACK(Teal) RACK(Indigo) CHRG(Amber) | BFS=Emerald Dijkstra=Indigo | PK=Circ CR=Dia HD=Hex",
                 28.0f, 79.0f, 11, COL_TEXT_MUTED, false);

    // Zoom & Scroll controls top-right inside map canvas
    sf::FloatRect zOut(688.0f, 74.0f, 30.0f, 26.0f);
    sf::FloatRect zPct(722.0f, 74.0f, 52.0f, 26.0f);
    sf::FloatRect zIn(778.0f, 74.0f, 30.0f, 26.0f);
    sf::FloatRect zFit(812.0f, 74.0f, 36.0f, 26.0f);
    sf::FloatRect sUp(852.0f, 74.0f, 30.0f, 26.0f);
    sf::FloatRect sDn(886.0f, 74.0f, 30.0f, 26.0f);

    drawBox(zOut, zOut.contains(mf) ? COL_BTN_SOFT_HOV : COL_BTN_SOFT,
            zOut.contains(mf) ? COL_ACCENT_INDIGO : COL_BORDER, 1.0f);
    drawTextCenter("-", zOut, 14, COL_TEXT_DARK, true);
    registerRegion(zOut, VA_ZOOM_OUT);

    ostringstream zs;
    zs << static_cast<int>(round(zoomLevel * 100.0f)) << "%";
    drawBox(zPct, COL_WHITE, COL_BORDER, 1.0f);
    drawTextCenter(zs.str(), zPct, 11, COL_TEXT_DARK, true);

    drawBox(zIn, zIn.contains(mf) ? COL_BTN_SOFT_HOV : COL_BTN_SOFT,
            zIn.contains(mf) ? COL_ACCENT_INDIGO : COL_BORDER, 1.0f);
    drawTextCenter("+", zIn, 14, COL_TEXT_DARK, true);
    registerRegion(zIn, VA_ZOOM_IN);

    drawBox(zFit, zFit.contains(mf) ? COL_BTN_DARK_HOV : COL_BTN_DARK, COL_BTN_DARK, 1.0f);
    drawTextCenter("Fit", zFit, 11, COL_TEXT_LIGHT, true);
    registerRegion(zFit, VA_FIT_VIEW);

    drawBox(sUp, sUp.contains(mf) ? COL_BTN_SOFT_HOV : COL_BTN_SOFT,
            sUp.contains(mf) ? COL_ACCENT_INDIGO : COL_BORDER, 1.0f);
    drawTextCenter("Up", sUp, 11, COL_TEXT_DARK, true);
    registerRegion(sUp, VA_SCROLL_UP);

    drawBox(sDn, sDn.contains(mf) ? COL_BTN_SOFT_HOV : COL_BTN_SOFT,
            sDn.contains(mf) ? COL_ACCENT_INDIGO : COL_BORDER, 1.0f);
    drawTextCenter("Dn", sDn, 11, COL_TEXT_DARK, true);
    registerRegion(sDn, VA_SCROLL_DOWN);

    // Selected locations pill bottom-left inside map canvas
    string s1 = selectedLoc1.empty() ? "--" : selectedLoc1;
    string s2 = selectedLoc2.empty() ? "--" : selectedLoc2;
    sf::FloatRect selPill(20.0f, 688.0f, 272.0f, 24.0f);
    drawBox(selPill, COL_CARD_INNER, COL_BORDER, 1.2f);
    drawTextLeft("Selected: " + s1 + " -> " + s2 + " (click nodes)", 28.0f, 692.0f, 11, COL_TEXT_DARK, true);

    // Sleek cool-slate scrollbar tracks + slate thumbs
    drawBox(vertScrollTrack, sf::Color(232, 237, 244), COL_BORDER, 1.0f);
    drawBox(getVertThumbRect(), COL_SCROLL_THUMB, COL_EDGE_OPEN, 1.0f);

    drawBox(horizScrollTrack, sf::Color(232, 237, 244), COL_BORDER, 1.0f);
    drawBox(getHorizThumbRect(), COL_SCROLL_THUMB, COL_EDGE_OPEN, 1.0f);
}

void Visualizer::renderBottomActionBar() {
    drawBox(sf::FloatRect(12.0f, 744.0f, 932.0f, 46.0f), COL_WHITE, COL_BORDER, 1.5f);
    sf::Color stCol = statusIsError ? COL_EDGE_BLOCKED : COL_TEXT_DARK;
    int stLen = static_cast<int>(statusText.length());
    if (stLen <= 76) {
        drawTextLeft(statusText, 22.0f, 758.0f, 12, stCol, statusIsError);
    } else {
        int splitAt = 76;
        while (splitAt > 30 && statusText[splitAt] != ' ') {
            --splitAt;
        }
        if (splitAt <= 30) {
            splitAt = 76;
        }
        string line1 = statusText.substr(0, splitAt);
        string line2 = statusText.substr(splitAt);
        if (!line2.empty() && line2[0] == ' ') {
            line2 = line2.substr(1);
        }
        drawTextLeft(line1, 22.0f, 749.0f, 11, stCol, statusIsError);
        drawTextLeft(line2, 22.0f, 767.0f, 11, stCol, statusIsError);
    }

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    const int quickCount = 5;
    string labels[quickCount] = { "Block", "Reopen", "Del Edge", "Recalc", "Cancel" };
    int codes[quickCount] = {
        VA_BLOCK_EDGE, VA_REOPEN_EDGE, VA_REMOVE_EDGE, VA_RECALC_ROUTE, VA_CANCEL_ASSIGN
    };

    float startX = 626.0f;
    for (int i = 0; i < quickCount; ++i) {
        sf::FloatRect btn(startX + static_cast<float>(i) * 62.0f, 752.0f, 58.0f, 30.0f);
        bool hovered = btn.contains(mf);
        bool isDestructive = (codes[i] == VA_BLOCK_EDGE || codes[i] == VA_REMOVE_EDGE || codes[i] == VA_CANCEL_ASSIGN);
        sf::Color fill = COL_BTN_SOFT;
        sf::Color out = COL_BORDER;
        sf::Color txt = isDestructive ? sf::Color(185, 28, 28) : COL_TEXT_DARK;
        if (hovered) {
            fill = isDestructive ? sf::Color(254, 226, 226) : COL_BTN_SOFT_HOV;
            out = isDestructive ? COL_EDGE_BLOCKED : COL_ACCENT_INDIGO;
        }
        drawBox(btn, fill, out, 1.0f);
        drawTextCenter(labels[i], btn, 11, txt, true);
        registerRegion(btn, codes[i]);
    }
}

void Visualizer::renderRightHudPanel(WarehouseSystem& sys) {
    float hx = 954.0f;
    float hw = 434.0f;

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    // Sidebar backdrop (#EEF2F6) & left divider (#CBD5E1)
    drawBox(sf::FloatRect(948.0f, 60.0f, 446.0f, 734.0f),
            sf::Color(238, 242, 246), sf::Color(238, 242, 246), 0.0f);
    drawThickLine(sf::Vector2f(948.0f, 60.0f), sf::Vector2f(948.0f, 794.0f),
                  1.5f, sf::Color(203, 213, 225));

    // Sidebar top header
    drawTextLeft("OPERATIONS INSPECTOR", 956.0f, 66.0f, 13, COL_TEXT_DARK, true);
    drawTextRight("Live DSA State", 1384.0f, 68.0f, 11, COL_TEXT_MUTED, false);

    // 1. Pending Orders Card (y = 94, h = 146, Indigo #4F46E5 accent)
    sf::FloatRect qCard(hx, 94.0f, hw, 146.0f);
    drawElevatedCard(qCard, COL_RACK_BORDER, false);
    drawTextLeft("1. Pending Orders", hx + 16.0f, 102.0f, 13, COL_TEXT_DARK, true);
    int pendingCnt = sys.getOrderManager().getPendingQueue().getSize();
    drawPillBadge("FCFS QUEUE | " + to_string(pendingCnt),
                  hx + hw - 12.0f, 100.0f, 20.0f,
                  COL_SEL_ROW, sf::Color(199, 210, 254), COL_RACK_BORDER, 10, true);

    OrderQueueNode* qn = sys.getOrderManager().getPendingQueue().getFrontNode();
    if (qn == nullptr) {
        drawTextLeft("Queue is empty.", hx + 16.0f, 140.0f, 12, COL_TEXT_MUTED);
    } else {
        int qi = 0;
        while (qn != nullptr && qi < 4) {
            Order* ord = qn->order;
            sf::FloatRect row(hx + 14.0f, 128.0f + static_cast<float>(qi) * 26.0f, hw - 26.0f, 23.0f);
            bool isSel = (ord->orderId == selectedOrderId);
            drawBox(row, isSel ? COL_SEL_ROW : COL_CARD_INNER,
                    isSel ? COL_RACK_BORDER : COL_BORDER, isSel ? 1.4f : 1.0f);

            float txtX = row.left + 8.0f;
            if (qi == 0) {
                drawPillBadge("NEXT", row.left + 6.0f, row.top + 3.0f, 17.0f,
                              COL_RACK_BORDER, COL_RACK_BORDER, COL_TEXT_LIGHT, 9, false);
                txtX = row.left + 52.0f;
            }

            ostringstream line;
            line << ord->orderId << " (" << ord->customerId << ") ";
            OrderItem* it = ord->itemsHead;
            int shownItems = 0;
            while (it != nullptr && shownItems < 2) {
                line << it->productId << "x" << it->getRemainingQuantity();
                if (it->next != nullptr && shownItems == 0) line << ",";
                it = it->next;
                ++shownItems;
            }
            if (it != nullptr) line << "...";

            string rowStr = line.str();
            int maxChars = (qi == 0) ? 38 : 44;
            if (static_cast<int>(rowStr.length()) > maxChars) {
                rowStr = rowStr.substr(0, maxChars - 3) + "...";
            }
            drawTextLeft(rowStr, txtX, row.top + 4.0f, 11, COL_TEXT_DARK, qi == 0 || isSel);
            registerRegion(row, VA_SEL_ORDER, ord->orderId);
            qn = qn->next;
            ++qi;
        }
    }

    // 2. Active Picking Plan Card (y = 250, h = 186, Teal #0D9488 accent)
    Order* activeOrd = nullptr;
    if (tripAnimActive && tripAnimOrder != nullptr) {
        activeOrd = tripAnimOrder;
    } else if (previewOrder != nullptr) {
        activeOrd = previewOrder;
    } else if (!selectedOrderId.empty()) {
        activeOrd = sys.getOrderManager().searchOrder(selectedOrderId);
    }

    bool highlightPlan = (awaitingShortageChoice || previewPlan != nullptr || tripAnimActive ||
                          (activeOrd != nullptr && activeOrd->activePlan != nullptr &&
                           activeOrd->activePlan->getNextUnexecutedTrip() != nullptr));
    sf::FloatRect aCard(hx, 250.0f, hw, 186.0f);
    drawElevatedCard(aCard, COL_PACK_GREEN, highlightPlan);
    drawTextLeft("2. Active Picking Plan", hx + 16.0f, 258.0f, 13, COL_TEXT_DARK, true);
    drawPillBadge("DIJKSTRA", hx + hw - 12.0f, 256.0f, 20.0f,
                  sf::Color(204, 251, 241), sf::Color(153, 246, 228), COL_PACK_GREEN, 10, true);

    if (awaitingShortageChoice && shortageOrder != nullptr) {
        drawTextLeft("Stock shortage on " + shortageOrder->orderId + "!", hx + 16.0f, 290.0f, 13, COL_EDGE_BLOCKED, true);
        drawTextLeft("Choose whether to reserve available stock or skip:", hx + 16.0f, 314.0f, 11, COL_TEXT_MUTED);
        sf::FloatRect pBtn(hx + 16.0f, 392.0f, 194.0f, 34.0f);
        sf::FloatRect sBtn(hx + 222.0f, 392.0f, 196.0f, 34.0f);
        drawBox(pBtn, pBtn.contains(mf) ? COL_PACK_BORDER : COL_PACK_GREEN, COL_PACK_BORDER, 1.2f);
        drawTextCenter("Reserve Partial", pBtn, 12, COL_TEXT_LIGHT, true);
        registerRegion(pBtn, VA_PARTIAL_YES);
        drawBox(sBtn, sBtn.contains(mf) ? COL_BTN_DARK_HOV : COL_BTN_DARK, COL_BTN_DARK, 1.2f);
        drawTextCenter("Skip Order", sBtn, 12, COL_TEXT_LIGHT, true);
        registerRegion(sBtn, VA_PARTIAL_SKIP);
    } else if (previewPlan != nullptr && previewOrder != nullptr) {
        ostringstream ps;
        ps << "PREVIEW: " << previewOrder->orderId << " -> Robot " << previewPlan->robotId;
        drawTextLeft(ps.str(), hx + 16.0f, 288.0f, 12, COL_ROUTE_INDIGO, true);

        Trip* t1 = previewPlan->tripsHead;
        double cap = 0.0;
        Robot* r = sys.getFleet().findRobot(previewPlan->robotId);
        if (r != nullptr) cap = r->getMaxCapacity();

        ostringstream info;
        info << "Trips: " << previewPlan->tripCount
             << " | Dist: " << previewPlan->totalDistance
             << " | Est Bat: " << fixed << setprecision(1) << previewPlan->totalEstimatedBattery << "%";
        drawTextLeft(info.str(), hx + 16.0f, 312.0f, 11, COL_TEXT_DARK);

        if (t1 != nullptr) {
            ostringstream w;
            w << "Trip 1 Weight: " << fixed << setprecision(1) << t1->tripWeight << " / " << cap << " kg";
            drawTextLeft(w.str(), hx + 16.0f, 334.0f, 11, COL_TEXT_MUTED, true);
        }

        sf::FloatRect cBtn(hx + 16.0f, 392.0f, 194.0f, 34.0f);
        sf::FloatRect dBtn(hx + 222.0f, 392.0f, 196.0f, 34.0f);
        drawBox(cBtn, cBtn.contains(mf) ? COL_PACK_BORDER : COL_PACK_GREEN, COL_PACK_BORDER, 1.2f);
        drawTextCenter("Confirm & Reserve", cBtn, 12, COL_TEXT_LIGHT, true);
        registerRegion(cBtn, VA_CONFIRM_PLAN);
        drawBox(dBtn, dBtn.contains(mf) ? sf::Color(185, 28, 28) : COL_EDGE_BLOCKED, COL_EDGE_BLOCKED, 1.2f);
        drawTextCenter("Discard Preview", dBtn, 12, COL_TEXT_LIGHT, true);
        registerRegion(dBtn, VA_DISCARD_PLAN);
    } else if (activeOrd != nullptr && activeOrd->activePlan != nullptr) {
        PickingPlan* p = activeOrd->activePlan;
        Trip* nt = p->getNextUnexecutedTrip();
        Robot* r = sys.getFleet().findRobot(p->robotId);
        double maxCap = (r != nullptr) ? r->getMaxCapacity() : 0.0;

        drawTextLeft("Order: " + activeOrd->orderId + " | Robot: " + p->robotId +
                     " (" + OrderManager::statusToString(activeOrd->status) + ")",
                     hx + 16.0f, 286.0f, 12, COL_TEXT_DARK, true);

        if (nt != nullptr) {
            double shownWt = tripAnimActive ? tripAnimCargo : nt->tripWeight;
            double shownBat = tripAnimActive ? tripAnimBattery : ((r != nullptr) ? r->getBatteryLevel() : 0.0);
            ostringstream tr;
            tr << "Trip #" << nt->tripNumber << ": " << nt->startLocationId << " -> " << nt->packingStationId;
            drawTextLeft(tr.str(), hx + 16.0f, 308.0f, 11, COL_RACK_BORDER, true);

            ostringstream stats;
            stats << "Weight: " << fixed << setprecision(1) << shownWt << "/" << maxCap
                  << "kg | Dist: " << nt->tripDistance
                  << " | Bat: " << shownBat << "% (Est -" << nt->estimatedBattery << "%)";
            drawTextLeft(stats.str(), hx + 16.0f, 328.0f, 11, COL_TEXT_DARK);

            ostringstream stops;
            stops << "Stops: ";
            TripStop* ts = nt->stopsHead;
            int cnt = 0;
            while (ts != nullptr && cnt < 3) {
                stops << ts->rackId << "(" << ts->productId << "x" << ts->quantity << ")";
                if (ts->next != nullptr) stops << "->";
                ts = ts->next;
                ++cnt;
            }
            if (ts != nullptr) stops << "...";
            drawTextLeft(stops.str(), hx + 16.0f, 350.0f, 11, COL_TEXT_MUTED);

            sf::FloatRect exBtn(hx + 16.0f, 392.0f, 194.0f, 34.0f);
            sf::FloatRect caBtn(hx + 222.0f, 392.0f, 196.0f, 34.0f);
            drawBox(exBtn, exBtn.contains(mf) ? COL_PACK_BORDER : COL_PACK_GREEN, COL_PACK_BORDER, 1.2f);
            drawTextCenter("Execute Next Trip", exBtn, 12, COL_TEXT_LIGHT, true);
            registerRegion(exBtn, VA_EXEC_TRIP);
            drawBox(caBtn, caBtn.contains(mf) ? sf::Color(185, 28, 28) : COL_EDGE_BLOCKED, COL_EDGE_BLOCKED, 1.2f);
            drawTextCenter("Cancel Assignment", caBtn, 12, COL_TEXT_LIGHT, true);
            registerRegion(caBtn, VA_CANCEL_ASSIGN);
        } else {
            drawTextLeft("All trips completed!", hx + 16.0f, 316.0f, 13, COL_PACK_GREEN, true);
            drawTextLeft("This order has been fulfilled and finalized.", hx + 16.0f, 340.0f, 11, COL_TEXT_MUTED);
        }
    } else {
        drawTextLeft("No order active yet.", hx + 16.0f, 288.0f, 12, COL_TEXT_DARK, true);
        drawTextLeft("1) Click 'Plan Order' to assign best robot", hx + 16.0f, 312.0f, 11, COL_TEXT_MUTED);
        drawTextLeft("2) Click 'Confirm & Reserve' to lock stock", hx + 16.0f, 333.0f, 11, COL_TEXT_MUTED);
        drawTextLeft("3) Click 'Exec Trip' to animate delivery", hx + 16.0f, 354.0f, 11, COL_TEXT_MUTED);
    }

    // 3. Robot Fleet Card (y = 446, h = 218, Amber #D97706 accent)
    sf::FloatRect fCard(hx, 446.0f, hw, 218.0f);
    sf::Color amberAccent(217, 119, 6);
    drawElevatedCard(fCard, amberAccent, false);
    drawTextLeft("3. Robot Fleet", hx + 16.0f, 453.0f, 13, COL_TEXT_DARK, true);
    drawPillBadge("LINKED LIST", hx + hw - 12.0f, 451.0f, 20.0f,
                  sf::Color(254, 243, 199), sf::Color(253, 230, 138), amberAccent, 10, true);
    drawTextLeft("Click a robot to charge or toggle maintenance", hx + 16.0f, 474.0f, 10, COL_TEXT_MUTED);

    double sumBat = 0.0;
    int totalUnits = 0;
    for (RobotListNode* bn = sys.getFleet().getHead(); bn != nullptr; bn = bn->next) {
        sumBat += bn->robot->getBatteryLevel();
        ++totalUnits;
    }

    RobotListNode* rn = sys.getFleet().getHead();
    int ri = 0;
    while (rn != nullptr && ri < 6) {
        Robot* r = rn->robot;
        sf::FloatRect row(hx + 14.0f, 493.0f + static_cast<float>(ri) * 23.0f, hw - 26.0f, 21.0f);
        bool sel = (r->getId() == selectedRobotId);
        drawBox(row, sel ? COL_SEL_ROW : COL_CARD_INNER,
                sel ? COL_RACK_BORDER : COL_BORDER, sel ? 1.4f : 1.0f);

        sf::Color dotCol = COL_PICKER;
        if (r->getStatus() == ROBOT_UNAVAILABLE || r->needsCharging()) {
            dotCol = COL_EDGE_BLOCKED;
        } else if (r->getStatus() == ROBOT_CHARGING || r->getStatus() == ROBOT_WAITING_CHARGING) {
            dotCol = COL_CHARGE_AMBER;
        } else if (r->getStatus() == ROBOT_ASSIGNED) {
            dotCol = COL_RACK_BORDER;
        }
        sf::CircleShape dot(3.8f);
        dot.setOrigin(3.8f, 3.8f);
        dot.setPosition(row.left + 10.0f, row.top + 10.5f);
        dot.setFillColor(dotCol);
        window.draw(dot);

        string tp = "[PK]";
        if (r->getType() == TYPE_CARRIER) tp = "[CR]";
        else if (r->getType() == TYPE_HEAVY_DUTY) tp = "[HD]";

        ostringstream rs;
        rs << r->getId() << " " << tp << " " << r->getCurrentLocation()
           << " | " << fixed << setprecision(1) << r->getBatteryLevel() << "% | "
           << Robot::statusToString(r->getStatus());
        bool isLow = (r->getBatteryLevel() < 20.0);
        sf::Color rCol = isLow ? COL_EDGE_BLOCKED : COL_TEXT_DARK;
        drawTextLeft(rs.str(), row.left + 20.0f, row.top + 3.0f, 11, rCol, sel || isLow);
        registerRegion(row, VA_SEL_ROBOT, r->getId());
        rn = rn->next;
        ++ri;
    }

    // Bottom Avg Fleet Battery bar inside Robot Fleet Card
    int avgPct = (totalUnits > 0) ? static_cast<int>(round(sumBat / static_cast<double>(totalUnits))) : 0;
    if (avgPct < 0) avgPct = 0;
    if (avgPct > 100) avgPct = 100;
    drawTextLeft("Avg Fleet Battery: " + to_string(avgPct) + "%", hx + 16.0f, 635.0f, 11, COL_TEXT_DARK, true);
    drawBox(sf::FloatRect(hx + 16.0f, 653.0f, hw - 28.0f, 6.0f), sf::Color(226, 232, 240), COL_BORDER, 0.5f);
    float healthW = (hw - 28.0f) * (static_cast<float>(avgPct) / 100.0f);
    if (healthW > 0.0f) {
        drawBox(sf::FloatRect(hx + 16.0f, 653.0f, healthW, 6.0f), amberAccent, amberAccent, 0.0f);
    }

    // 4. Undo History Card (y = 674, h = 114)
    int undoSize = sys.getUndoStack().getSize();
    sf::Color undoAccent = (undoSize > 0) ? COL_RACK_BORDER : COL_TEXT_MUTED;
    sf::FloatRect uCard(hx, 674.0f, hw, 114.0f);
    drawElevatedCard(uCard, undoAccent, undoSize > 0);
    drawTextLeft("4. Undo History", hx + 16.0f, 681.0f, 13, COL_TEXT_DARK, true);
    drawPillBadge("STACK | " + to_string(undoSize), hx + hw - 12.0f, 679.0f, 20.0f,
                  (undoSize > 0) ? COL_SEL_ROW : sf::Color(241, 245, 249),
                  (undoSize > 0) ? sf::Color(199, 210, 254) : COL_BORDER,
                  (undoSize > 0) ? COL_RACK_BORDER : COL_TEXT_MUTED, 10, true);

    const UndoRecord* topRec = sys.getUndoStack().getTopNode();
    if (topRec == nullptr) {
        drawTextLeft("No reversible actions yet (Tracks Block Path,", hx + 16.0f, 709.0f, 11, COL_TEXT_MUTED);
        drawTextLeft("Stock Edit, Maintenance).", hx + 16.0f, 727.0f, 11, COL_TEXT_MUTED);
    } else if (topRec->type == OP_QUANTITY_UPDATE) {
        ostringstream us;
        us << "[Qty Update] " << topRec->productId << " @ " << topRec->rackId
           << " (" << topRec->oldQuantity << " -> " << topRec->newQuantity << ")";
        drawTextLeft(us.str(), hx + 16.0f, 712.0f, 11, COL_TEXT_DARK, true);
    } else if (topRec->type == OP_BLOCK_PATHWAY) {
        drawTextLeft("[Block Pathway] " + topRec->locId1 + " <-> " + topRec->locId2 +
                     " (Old: " + topRec->oldPathStatus + ")", hx + 16.0f, 712.0f, 11, COL_TEXT_DARK, true);
    } else if (topRec->type == OP_MAINTENANCE_CHANGE) {
        drawTextLeft("[Maintenance] " + topRec->robotId + " (Old: " + topRec->oldRobotStatus + ")",
                     hx + 16.0f, 712.0f, 11, COL_TEXT_DARK, true);
    }

    drawTextLeft("Menu [=] top-left for Insertions, Options, AVL Tree & Console",
                 hx + 16.0f, 766.0f, 10, COL_TEXT_MUTED);
}

void Visualizer::renderHamburgerDrawer() {
    sf::FloatRect drawer(12.0f, 60.0f, 276.0f, 556.0f);
    drawBox(drawer, COL_WHITE, sf::Color(203, 213, 225), 2.0f);
    drawBox(sf::FloatRect(12.0f, 60.0f, 276.0f, 36.0f), COL_HEADER_DARK, COL_HEADER_DARK, 0.0f);
    drawTextLeft("SYSTEM MENU (3-BAR)", 24.0f, 69.0f, 14, COL_TEXT_LIGHT, true);

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    const int rowCount = 16;
    string texts[rowCount] = {
        "WAREHOUSE & INVENTORY",
        "+ Add Location",
        "+ Add Pathway",
        "+ Insert Product",
        "+ Add Rack Entry",
        "Update Rack Stock",
        "View AVL Tree",
        "ORDERS & FLEET",
        "+ New Customer Order",
        "+ Register Robot",
        "Toggle Maintenance",
        "SYSTEM",
        "Options",
        "Reload Data Files",
        "Switch to Console Mode",
        "Exit"
    };
    int codes[rowCount] = {
        VA_NONE,
        VA_OPEN_MODAL,
        VA_OPEN_MODAL,
        VA_OPEN_MODAL,
        VA_OPEN_MODAL,
        VA_OPEN_MODAL,
        VA_VIEW_AVL,
        VA_NONE,
        VA_OPEN_MODAL,
        VA_OPEN_MODAL,
        VA_TOGGLE_MAINT,
        VA_NONE,
        VA_OPEN_OPTIONS,
        VA_RELOAD,
        VA_SWITCH_CONSOLE,
        VA_CLOSE
    };
    string payloads[rowCount] = {
        "",
        to_string(VM_ADD_LOC),
        to_string(VM_ADD_EDGE),
        to_string(VM_INSERT_PRODUCT),
        to_string(VM_ADD_RACK_ENTRY),
        to_string(VM_UPDATE_STOCK),
        "",
        "",
        to_string(VM_CREATE_ORDER),
        to_string(VM_REGISTER_ROBOT),
        "",
        "",
        "",
        "",
        "",
        ""
    };

    float y = 102.0f;
    for (int i = 0; i < rowCount; ++i) {
        if (codes[i] == VA_NONE) {
            if (i > 0) {
                y += 4.0f;
            }
            drawTextLeft(texts[i], 22.0f, y, 11, COL_TEXT_MUTED, true);
            y += 20.0f;
        } else {
            sf::FloatRect item(22.0f, y, 256.0f, 28.0f);
            bool hovered = item.contains(mf);
            bool isDanger = (codes[i] == VA_CLOSE);
            bool isSwitch = (codes[i] == VA_SWITCH_CONSOLE);
            sf::Color fill = COL_BTN_SOFT;
            sf::Color out = sf::Color(226, 232, 240);
            sf::Color txt = COL_TEXT_DARK;
            if (isDanger) {
                fill = hovered ? COL_EDGE_BLOCKED : sf::Color(254, 242, 242);
                out = COL_EDGE_BLOCKED;
                txt = hovered ? COL_TEXT_LIGHT : COL_EDGE_BLOCKED;
            } else if (isSwitch) {
                fill = hovered ? COL_BTN_DARK_HOV : COL_BTN_DARK;
                out = COL_BTN_DARK;
                txt = COL_TEXT_LIGHT;
            } else if (hovered) {
                fill = COL_BTN_SOFT_HOV;
                out = COL_RACK_BORDER;
            }
            drawBox(item, fill, out, 1.1f);
            drawTextLeft(texts[i], item.left + 12.0f, item.top + 5.0f, 12, txt, true);
            registerRegion(item, codes[i], payloads[i]);
            y += 33.0f;
        }
    }
}

void Visualizer::renderAVLOverlay(WarehouseSystem& sys) {
    drawBox(sf::FloatRect(0.0f, 0.0f, 1400.0f, 800.0f),
            sf::Color(15, 23, 42, 130), sf::Color(15, 23, 42, 130), 0.0f);

    sf::FloatRect card(60.0f, 52.0f, 1280.0f, 696.0f);
    drawBox(card, COL_WHITE, sf::Color(203, 213, 225), 2.0f);
    drawBox(sf::FloatRect(60.0f, 52.0f, 1280.0f, 44.0f), COL_HEADER_DARK, COL_HEADER_DARK, 0.0f);
    drawTextLeft("PRODUCT INVENTORY (AVL TREE)", 80.0f, 62.0f, 16, COL_TEXT_LIGHT, true);

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));
    sf::FloatRect closeBtn(1236.0f, 59.0f, 90.0f, 30.0f);
    drawBox(closeBtn, closeBtn.contains(mf) ? sf::Color(185, 28, 28) : COL_EDGE_BLOCKED, COL_EDGE_BLOCKED, 1.0f);
    drawTextCenter("Close", closeBtn, 12, COL_TEXT_LIGHT, true);
    registerRegion(closeBtn, VA_CLOSE_AVL);

    const ProductNode* root = sys.getInventory().getRoot();
    int totalNodes = 0;
    int maxDepth = 0;
    countAvlTree(root, 0, totalNodes, maxDepth);

    if (totalNodes <= 0) {
        drawTextCenter("Inventory AVL tree is currently empty.", card, 15, COL_TEXT_MUTED, true);
        return;
    }

    AvlVisualNode* arr = new AvlVisualNode[totalNodes];
    float leftX = (totalNodes > 1) ? 130.0f : 700.0f;
    float colStep = (totalNodes > 1) ? (1140.0f / static_cast<float>(totalNodes - 1)) : 0.0f;
    float yStep = (maxDepth > 0) ? (380.0f / static_cast<float>(maxDepth)) : 0.0f;
    if (yStep > 105.0f) {
        yStep = 105.0f;
    }

    int nextRank = 0;
    int writeIdx = 0;
    buildAvlLayout(root, 0, leftX, colStep, 150.0f, yStep, nextRank, writeIdx, arr);

    // Draw parent-to-child AVL edges first in clean slate gray
    for (int i = 0; i < writeIdx; ++i) {
        sf::Vector2f pPos(arr[i].x, arr[i].y);
        if (arr[i].leftIdx >= 0) {
            sf::Vector2f lPos(arr[arr[i].leftIdx].x, arr[arr[i].leftIdx].y);
            drawThickLine(pPos, lPos, 2.0f, COL_EDGE_OPEN);
        }
        if (arr[i].rightIdx >= 0) {
            sf::Vector2f rPos(arr[arr[i].rightIdx].x, arr[arr[i].rightIdx].y);
            drawThickLine(pPos, rPos, 2.0f, COL_EDGE_OPEN);
        }
    }

    // Draw soft-indigo AVL nodes and collect low-stock alerts via manual in-order stack
    float boxW = 92.0f;
    if (colStep > 10.0f && (colStep - 6.0f) < boxW) {
        boxW = colStep - 6.0f;
    }
    if (boxW < 72.0f) {
        boxW = 72.0f;
    }
    float boxH = 56.0f;

    for (int i = 0; i < writeIdx; ++i) {
        const ProductNode* pn = arr[i].node;
        int bf = sys.getInventory().getBalanceFactorPublic(pn);
        int avail = sys.getInventory().calculateAvailableStock(pn);
        bool lowStock = (avail < pn->reorderLevel);

        sf::FloatRect nb(arr[i].x - boxW * 0.5f, arr[i].y - boxH * 0.5f, boxW, boxH);
        drawBox(nb, COL_RACK_FILL, lowStock ? COL_EDGE_BLOCKED : COL_RACK_BORDER, lowStock ? 2.2f : 1.8f);
        drawTextCenter(pn->productId, sf::FloatRect(nb.left, nb.top + 3.0f, nb.width, 16.0f),
                       12, COL_TEXT_DARK, true);

        ostringstream hbf;
        hbf << "H:" << pn->height << " BF:" << bf;
        drawTextCenter(hbf.str(), sf::FloatRect(nb.left, nb.top + 20.0f, nb.width, 15.0f),
                       10, COL_TEXT_DARK, false);

        ostringstream avs;
        avs << "Av:" << avail;
        drawTextCenter(avs.str(), sf::FloatRect(nb.left, nb.top + 36.0f, nb.width, 15.0f),
                       10, lowStock ? COL_EDGE_BLOCKED : COL_PACK_GREEN, true);
    }

    // Footer card showing AVL summary and low-stock reorder alerts (manual stack walk)
    sf::FloatRect footer(84.0f, 628.0f, 1232.0f, 98.0f);
    drawBox(footer, COL_CARD_INNER, sf::Color(203, 213, 225), 1.2f);

    ostringstream hdr;
    hdr << "Total Products: " << totalNodes << "   |   AVL Tree Height: " << root->height
        << "   |   Root: " << root->productId << " (" << root->name << ")";
    drawTextLeft(hdr.str(), 100.0f, 638.0f, 13, COL_TEXT_DARK, true);

    const ProductNode** stk = new const ProductNode*[totalNodes];
    int top = 0;
    const ProductNode* curr = root;
    string lowList = "";
    int lowCount = 0;

    while (curr != nullptr || top > 0) {
        while (curr != nullptr) {
            stk[top++] = curr;
            curr = curr->left;
        }
        curr = stk[--top];
        int av = sys.getInventory().calculateAvailableStock(curr);
        if (av < curr->reorderLevel) {
            if (!lowList.empty()) {
                lowList += ", ";
            }
            lowList += curr->productId + " (" + to_string(av) + "<" + to_string(curr->reorderLevel) + ")";
            ++lowCount;
        }
        curr = curr->right;
    }
    delete[] stk;
    delete[] arr;

    if (lowCount == 0) {
        drawTextLeft("Low-Stock Alerts: None (all products above reorder level).",
                     100.0f, 668.0f, 12, COL_PACK_GREEN, true);
    } else {
        drawTextLeft("Low-Stock Alerts (" + to_string(lowCount) + "): " + lowList,
                     100.0f, 668.0f, 12, COL_EDGE_BLOCKED, true);
    }
    drawTextLeft("Click 'Close' or press Esc to return to the warehouse map.",
                 100.0f, 696.0f, 11, COL_TEXT_MUTED, false);
}

void Visualizer::renderModalDialog() {
    drawBox(sf::FloatRect(0.0f, 0.0f, 1400.0f, 800.0f),
            sf::Color(15, 23, 42, 130), sf::Color(15, 23, 42, 130), 0.0f);

    float w = 560.0f;
    float h = 152.0f + static_cast<float>(modal.fieldCount) * 62.0f;
    float x = (1400.0f - w) * 0.5f;
    float y = (800.0f - h) * 0.5f;

    sf::FloatRect box(x, y, w, h);
    drawBox(box, COL_WHITE, sf::Color(203, 213, 225), 2.0f);
    drawBox(sf::FloatRect(x, y, w, 40.0f), COL_HEADER_DARK, COL_HEADER_DARK, 0.0f);
    drawTextLeft(modal.title, x + 16.0f, y + 9.0f, 15, COL_TEXT_LIGHT, true);

    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    float fy = y + 54.0f;
    for (int i = 0; i < modal.fieldCount; ++i) {
        drawTextLeft(modal.labels[i], x + 22.0f, fy, 12, COL_TEXT_DARK, true);
        sf::FloatRect inp(x + 22.0f, fy + 20.0f, w - 44.0f, 32.0f);
        bool isAct = (i == modal.activeField);
        drawBox(inp, COL_WHITE,
                isAct ? COL_RACK_BORDER : sf::Color(203, 213, 225), isAct ? 2.2f : 1.4f);

        string shown = modal.values[i];
        if (isAct && sin(elapsedClock * 6.0f) > 0.0f) {
            shown += "|";
        }
        drawTextLeft(shown, inp.left + 10.0f, inp.top + 6.0f, 13, COL_TEXT_DARK, false);
        registerRegion(inp, VA_MODAL_FIELD, to_string(i));
        fy += 62.0f;
    }

    if (statusIsError && !statusText.empty()) {
        drawTextLeft(statusText, x + 22.0f, fy, 12, COL_EDGE_BLOCKED, true);
    }

    sf::FloatRect subBtn(x + w - 236.0f, y + h - 48.0f, 102.0f, 34.0f);
    sf::FloatRect canBtn(x + w - 124.0f, y + h - 48.0f, 102.0f, 34.0f);

    drawBox(subBtn, subBtn.contains(mf) ? COL_PACK_BORDER : COL_PACK_GREEN, COL_PACK_BORDER, 1.2f);
    drawTextCenter("Submit", subBtn, 13, COL_TEXT_LIGHT, true);
    registerRegion(subBtn, VA_MODAL_SUBMIT);

    drawBox(canBtn, canBtn.contains(mf) ? COL_BTN_SOFT_HOV : COL_WHITE,
            canBtn.contains(mf) ? COL_RACK_BORDER : sf::Color(203, 213, 225), 1.4f);
    drawTextCenter("Cancel", canBtn, 13,
                   canBtn.contains(mf) ? COL_TEXT_DARK : sf::Color(71, 85, 105), true);
    registerRegion(canBtn, VA_MODAL_CANCEL);
}

void Visualizer::renderTitleScreen(WarehouseSystem& sys) {
    window.setView(window.getDefaultView());
    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    // Crisp cool-white architectural grid backdrop
    drawBox(sf::FloatRect(0.0f, 0.0f, 1400.0f, 800.0f), sf::Color(248, 250, 252), sf::Color(248, 250, 252), 0.0f);
    for (float gx = 40.0f; gx < 1400.0f; gx += 40.0f) {
        sf::RectangleShape vline(sf::Vector2f(1.0f, 800.0f));
        vline.setPosition(gx, 0.0f);
        vline.setFillColor(sf::Color(226, 232, 240, 125));
        window.draw(vline);
    }
    for (float gy = 40.0f; gy < 800.0f; gy += 40.0f) {
        sf::RectangleShape hline(sf::Vector2f(1400.0f, 1.0f));
        hline.setPosition(0.0f, gy);
        hline.setFillColor(sf::Color(226, 232, 240, 125));
        window.draw(hline);
    }

    // Soft translucent Indigo & Teal corner geometric accents
    sf::CircleShape glowIndigo(220.0f);
    glowIndigo.setPosition(-90.0f, -95.0f);
    glowIndigo.setFillColor(sf::Color(99, 102, 241, 20));
    window.draw(glowIndigo);

    sf::CircleShape glowTeal(240.0f);
    glowTeal.setPosition(1030.0f, 470.0f);
    glowTeal.setFillColor(sf::Color(13, 148, 136, 20));
    window.draw(glowTeal);

    sf::CircleShape ringIndigo(145.0f);
    ringIndigo.setPosition(1165.0f, -45.0f);
    ringIndigo.setFillColor(sf::Color(0, 0, 0, 0));
    ringIndigo.setOutlineThickness(2.0f);
    ringIndigo.setOutlineColor(sf::Color(99, 102, 241, 28));
    window.draw(ringIndigo);

    // Top pill badge
    string tagStr = "CL2001 | DATA STRUCTURES SEMESTER PROJECT";
    float tagW = 320.0f;
    if (fontLoaded) {
        sf::Text mt(tagStr, font, 11);
        mt.setStyle(sf::Text::Bold);
        tagW = mt.getLocalBounds().width + 32.0f;
    }
    sf::FloatRect tagRect((1400.0f - tagW) * 0.5f, 160.0f, tagW, 26.0f);
    drawBox(tagRect, COL_SEL_ROW, sf::Color(199, 210, 254), 1.0f);
    drawTextCenter(tagStr, tagRect, 11, COL_RACK_BORDER, true);

    // Frameless hero title & subtitle floating directly on grid
    drawTextCenter("INTELLIGENT WAREHOUSE ROBOT",
                   sf::FloatRect(100.0f, 202.0f, 1200.0f, 52.0f),
                   36, COL_HEADER_DARK, true);
    drawTextCenter("Automated Order Fulfillment & Fleet Visualizer",
                   sf::FloatRect(200.0f, 260.0f, 1000.0f, 26.0f),
                   16, sf::Color(71, 85, 105), false);

    // Sleek 120x3 Indigo + Teal accent bar below subtitle
    float accentW = 120.0f;
    float accentX = (1400.0f - accentW) * 0.5f;
    drawBox(sf::FloatRect(accentX, 298.0f, accentW * 0.5f, 3.0f), COL_RACK_BORDER, COL_RACK_BORDER, 0.0f);
    drawBox(sf::FloatRect(accentX + accentW * 0.5f, 298.0f, accentW * 0.5f, 3.0f), COL_PACK_GREEN, COL_PACK_GREEN, 0.0f);

    // Live data summary pill row computed directly from sys
    int locCnt = sys.getGraph().getLocationCount();
    int rackCnt = sys.getGraph().getRackCount();
    int robCnt = sys.getFleet().getRobotCount();
    int ordCnt = sys.getOrderManager().getPendingQueue().getSize();
    if (locCnt < 0) locCnt = 0;
    if (rackCnt < 0) rackCnt = 0;
    if (robCnt < 0) robCnt = 0;
    if (ordCnt < 0) ordCnt = 0;

    string statsLine = to_string(locCnt) + " Locations  |  " + to_string(rackCnt) + " Racks  |  " +
                       to_string(robCnt) + " Robots  |  " + to_string(ordCnt) + " Pending Orders";
    float statsW = 500.0f;
    if (fontLoaded) {
        sf::Text ms(statsLine, font, 13);
        ms.setStyle(sf::Text::Bold);
        statsW = ms.getLocalBounds().width + 52.0f;
        if (statsW < 460.0f) statsW = 460.0f;
    }
    sf::FloatRect statsPill((1400.0f - statsW) * 0.5f, 326.0f, statsW, 40.0f);
    drawBox(statsPill, sf::Color(255, 255, 255, 220), sf::Color(226, 232, 240), 1.1f);
    drawTextCenter(statsLine, statsPill, 13, COL_TEXT_DARK, true);

    // Primary hero navigation buttons with 2-layer drop shadow & color-inverting hover
    float btnW = 340.0f;
    float btnX = (1400.0f - btnW) * 0.5f;
    sf::FloatRect btns[3] = {
        sf::FloatRect(btnX, 396.0f, btnW, 48.0f),
        sf::FloatRect(btnX, 460.0f, btnW, 46.0f),
        sf::FloatRect(btnX, 522.0f, btnW, 46.0f)
    };
    string labels[3] = { "Start Program", "Options", "Exit" };
    int actions[3] = { VA_START_PROGRAM, VA_OPEN_OPTIONS, VA_CLOSE };
    unsigned int fontSizes[3] = { 15, 14, 14 };

    sf::Color normFill[3] = { COL_BTN_DARK, COL_WHITE, COL_WHITE };
    sf::Color normOut[3] = { COL_BTN_DARK, sf::Color(203, 213, 225), sf::Color(254, 202, 202) };
    sf::Color normTxt[3] = { COL_TEXT_LIGHT, COL_TEXT_DARK, COL_EDGE_BLOCKED };
    float normThick[3] = { 1.5f, 1.4f, 1.4f };

    sf::Color hovFill[3] = { COL_WHITE, COL_RACK_BORDER, COL_EDGE_BLOCKED };
    sf::Color hovOut[3] = { COL_BTN_DARK, COL_RACK_BORDER, COL_EDGE_BLOCKED };
    sf::Color hovTxt[3] = { COL_BTN_DARK, COL_TEXT_LIGHT, COL_TEXT_LIGHT };

    for (int i = 0; i < 3; ++i) {
        bool hov = btns[i].contains(mf);
        drawBox(sf::FloatRect(btns[i].left - 1.0f, btns[i].top + 4.0f, btns[i].width + 2.0f, btns[i].height + 2.0f),
                sf::Color(15, 23, 42, 14), sf::Color(0, 0, 0, 0), 0.0f);
        drawBox(sf::FloatRect(btns[i].left, btns[i].top + 2.0f, btns[i].width, btns[i].height + 1.0f),
                sf::Color(15, 23, 42, 24), sf::Color(0, 0, 0, 0), 0.0f);

        drawBox(btns[i], hov ? hovFill[i] : normFill[i], hov ? hovOut[i] : normOut[i], hov ? 2.0f : normThick[i]);
        drawTextCenter(labels[i], btns[i], fontSizes[i], hov ? hovTxt[i] : normTxt[i], true);
        registerRegion(btns[i], actions[i]);
    }

    // Clean footer caption centered below Exit button
    drawTextCenter("Manual C++ DSA Visualizer  |  Zero-STL Architecture",
                   sf::FloatRect(200.0f, 596.0f, 1000.0f, 24.0f),
                   12, COL_TEXT_MUTED, false);
}

void Visualizer::renderOptionsScreen() {
    window.setView(window.getDefaultView());
    sf::Vector2i mp = sf::Mouse::getPosition(window);
    sf::Vector2f mf(static_cast<float>(mp.x), static_cast<float>(mp.y));

    // Crisp cool-white architectural grid backdrop
    drawBox(sf::FloatRect(0.0f, 0.0f, 1400.0f, 800.0f), sf::Color(248, 250, 252), sf::Color(248, 250, 252), 0.0f);
    for (float gx = 40.0f; gx < 1400.0f; gx += 40.0f) {
        sf::RectangleShape vline(sf::Vector2f(1.0f, 800.0f));
        vline.setPosition(gx, 0.0f);
        vline.setFillColor(sf::Color(226, 232, 240, 125));
        window.draw(vline);
    }
    for (float gy = 40.0f; gy < 800.0f; gy += 40.0f) {
        sf::RectangleShape hline(sf::Vector2f(1400.0f, 1.0f));
        hline.setPosition(0.0f, gy);
        hline.setFillColor(sf::Color(226, 232, 240, 125));
        window.draw(hline);
    }

    sf::CircleShape glowIndigo(210.0f);
    glowIndigo.setPosition(-80.0f, -85.0f);
    glowIndigo.setFillColor(sf::Color(99, 102, 241, 18));
    window.draw(glowIndigo);

    sf::CircleShape glowTeal(225.0f);
    glowTeal.setPosition(1045.0f, 485.0f);
    glowTeal.setFillColor(sf::Color(13, 148, 136, 18));
    window.draw(glowTeal);

    // Centered elevated 640x470 Options hero card
    float cardW = 640.0f;
    float cardH = 470.0f;
    float cardX = (1400.0f - cardW) * 0.5f;
    float cardY = (800.0f - cardH) * 0.5f;

    drawBox(sf::FloatRect(cardX - 4.0f, cardY + 10.0f, cardW + 8.0f, cardH + 6.0f),
            sf::Color(15, 23, 42, 10), sf::Color(0, 0, 0, 0), 0.0f);
    drawBox(sf::FloatRect(cardX - 2.0f, cardY + 5.0f, cardW + 4.0f, cardH + 4.0f),
            sf::Color(15, 23, 42, 16), sf::Color(0, 0, 0, 0), 0.0f);
    drawBox(sf::FloatRect(cardX, cardY + 2.0f, cardW, cardH + 2.0f),
            sf::Color(15, 23, 42, 24), sf::Color(0, 0, 0, 0), 0.0f);

    drawBox(sf::FloatRect(cardX, cardY, cardW, cardH), COL_WHITE, sf::Color(203, 213, 225), 1.4f);

    // Deep obsidian header strip
    drawBox(sf::FloatRect(cardX, cardY, cardW, 58.0f), COL_HEADER_DARK, COL_HEADER_DARK, 0.0f);
    drawBox(sf::FloatRect(cardX, cardY + 58.0f, cardW * 0.5f, 3.0f), COL_RACK_BORDER, COL_RACK_BORDER, 0.0f);
    drawBox(sf::FloatRect(cardX + cardW * 0.5f, cardY + 58.0f, cardW * 0.5f, 3.0f), COL_PACK_GREEN, COL_PACK_GREEN, 0.0f);
    drawTextLeft("OPTIONS & PREFERENCES", cardX + 26.0f, cardY + 17.0f, 18, COL_TEXT_LIGHT, true);

    // 1. Animations toggle row
    float rowX = cardX + 28.0f;
    float rowW = cardW - 56.0f;
    sf::FloatRect animRow(rowX, cardY + 86.0f, rowW, 96.0f);
    drawBox(animRow, COL_CARD_INNER, sf::Color(220, 226, 236), 1.2f);
    drawTextLeft("Animations & Route Effects", animRow.left + 18.0f, animRow.top + 18.0f, 15, COL_TEXT_DARK, true);
    drawTextLeft("Controls progressive route sweeps, trip travel, charging slides, and waves.",
                 animRow.left + 18.0f, animRow.top + 46.0f, 12, COL_TEXT_MUTED, false);

    sf::FloatRect animPill(animRow.left + animRow.width - 114.0f, animRow.top + 30.0f, 96.0f, 36.0f);
    bool animHov = animPill.contains(mf);
    sf::Color animFill = animationsEnabled
        ? (animHov ? COL_PACK_BORDER : COL_PACK_GREEN)
        : (animHov ? sf::Color(100, 116, 139) : sf::Color(148, 163, 184));
    sf::Color animBorder = animationsEnabled ? COL_PACK_BORDER : sf::Color(100, 116, 139);
    drawBox(animPill, animFill, animBorder, 1.2f);
    drawTextCenter(animationsEnabled ? "ON" : "OFF", animPill, 13, COL_TEXT_LIGHT, true);
    registerRegion(animPill, VA_TOGGLE_ANIMATIONS);

    // 2. Sound toggle + Test Sound row
    sf::FloatRect sndRow(rowX, cardY + 200.0f, rowW, 132.0f);
    drawBox(sndRow, COL_CARD_INNER, sf::Color(220, 226, 236), 1.2f);
    drawTextLeft("UI Sound Feedback", sndRow.left + 18.0f, sndRow.top + 18.0f, 15, COL_TEXT_DARK, true);
    drawTextLeft("Zero-download Windows PCM feedback chimes for actions and completions.",
                 sndRow.left + 18.0f, sndRow.top + 46.0f, 12, COL_TEXT_MUTED, false);

    sf::FloatRect sndPill(sndRow.left + sndRow.width - 114.0f, sndRow.top + 20.0f, 96.0f, 36.0f);
    bool sndHov = sndPill.contains(mf);
    sf::Color sndFill = soundEnabled
        ? (sndHov ? COL_PACK_BORDER : COL_PACK_GREEN)
        : (sndHov ? sf::Color(100, 116, 139) : sf::Color(148, 163, 184));
    sf::Color sndBorder = soundEnabled ? COL_PACK_BORDER : sf::Color(100, 116, 139);
    drawBox(sndPill, sndFill, sndBorder, 1.2f);
    drawTextCenter(soundEnabled ? "ON" : "OFF", sndPill, 13, COL_TEXT_LIGHT, true);
    registerRegion(sndPill, VA_TOGGLE_SOUND);

    sf::FloatRect testBtn(sndRow.left + 18.0f, sndRow.top + 82.0f, 120.0f, 32.0f);
    bool testHov = testBtn.contains(mf);
    drawBox(testBtn, testHov ? COL_BTN_SOFT_HOV : COL_WHITE,
            testHov ? COL_RACK_BORDER : sf::Color(199, 210, 254), 1.3f);
    drawTextCenter("Test Sound", testBtn, 12, COL_RACK_BORDER, true);
    registerRegion(testBtn, VA_TEST_SOUND);

    if (!optionsNotice.empty()) {
        sf::Color noticeCol = soundEnabled ? COL_PACK_BORDER : COL_CHARGE_BORDER;
        drawTextLeft(optionsNotice, testBtn.left + testBtn.width + 14.0f, testBtn.top + 8.0f, 12, noticeCol, true);
    }

    // Bottom divider + Esc hint + Back button
    drawBox(sf::FloatRect(rowX, cardY + 378.0f, rowW, 1.0f),
            sf::Color(226, 232, 240), sf::Color(226, 232, 240), 0.0f);
    drawTextLeft("Press Esc to return  |  Changes take effect immediately",
                 rowX, cardY + 412.0f, 12, COL_TEXT_MUTED, false);

    sf::FloatRect backBtn(cardX + cardW - 152.0f, cardY + 400.0f, 124.0f, 40.0f);
    bool backHov = backBtn.contains(mf);
    drawBox(backBtn, backHov ? COL_BTN_DARK_HOV : COL_BTN_DARK, COL_BTN_DARK, 1.2f);
    drawTextCenter("Back", backBtn, 14, COL_TEXT_LIGHT, true);
    registerRegion(backBtn, VA_OPTIONS_BACK);
}

void Visualizer::renderFrame(WarehouseSystem& sys) {
    regionCount = 0;
    window.clear(COL_WIN_BG);

    if (currentScreen == VS_TITLE) {
        renderTitleScreen(sys);
    } else if (currentScreen == VS_OPTIONS) {
        renderOptionsScreen();
    } else {
        renderTopBar(sys);
        renderMapCanvas(sys);
        renderBottomActionBar();
        renderRightHudPanel(sys);

        if (hamburgerOpen) {
            renderHamburgerDrawer();
        }
        if (avlOverlayOpen) {
            renderAVLOverlay(sys);
        }
        if (modal.modalType != VM_NONE) {
            renderModalDialog();
        }
    }

    window.display();
}

void Visualizer::openModal(int modalType) {
    hamburgerOpen = false;
    avlOverlayOpen = false;
    modal.modalType = modalType;
    modal.activeField = 0;
    setStatus("Enter modal fields and click Submit.", false);
    for (int i = 0; i < 5; ++i) {
        modal.labels[i] = "";
        modal.values[i] = "";
    }

    if (modalType == VM_ADD_LOC) {
        modal.title = "Add Warehouse Location";
        modal.fieldCount = 3;
        modal.labels[0] = "Location ID (e.g. L17):";
        modal.labels[1] = "Type (RACK / PACKING / CHARGING):";
        modal.values[1] = "RACK";
        modal.labels[2] = "Location Name:";
    } else if (modalType == VM_ADD_EDGE) {
        modal.title = "Add Undirected Pathway";
        modal.fieldCount = 3;
        modal.labels[0] = "From Location ID (e.g. L01):";
        modal.values[0] = selectedLoc1;
        modal.labels[1] = "To Location ID (e.g. L02):";
        modal.values[1] = selectedLoc2;
        modal.labels[2] = "Distance (> 0):";
    } else if (modalType == VM_UPDATE_STOCK) {
        modal.title = "Update Product Rack Stock (Undoable)";
        modal.fieldCount = 3;
        modal.labels[0] = "Product ID (e.g. P101):";
        modal.labels[1] = "Rack ID (e.g. RK01):";
        modal.labels[2] = "New Quantity (>= 0):";
    } else if (modalType == VM_INSERT_PRODUCT) {
        modal.title = "Insert Product into AVL Inventory";
        modal.fieldCount = 4;
        modal.labels[0] = "Product ID (e.g. P111):";
        modal.labels[1] = "Product Name:";
        modal.labels[2] = "Unit Weight (kg > 0):";
        modal.labels[3] = "Reorder Level (>= 0):";
        modal.values[3] = "5";
    } else if (modalType == VM_ADD_RACK_ENTRY) {
        modal.title = "Add Stock Entry for Product Rack";
        modal.fieldCount = 3;
        modal.labels[0] = "Product ID (e.g. P101):";
        modal.labels[1] = "Rack ID (e.g. RK01):";
        modal.labels[2] = "Initial Quantity (>= 0):";
    } else if (modalType == VM_CREATE_ORDER) {
        modal.title = "New Customer Order (FCFS Queue)";
        modal.fieldCount = 3;
        modal.labels[0] = "Order ID (e.g. O111):";
        modal.labels[1] = "Customer ID (e.g. CU11):";
        modal.labels[2] = "Items (ProductID:Qty, e.g. P101:2,P102:3):";
    } else if (modalType == VM_REGISTER_ROBOT) {
        modal.title = "Register New Robot in Fleet";
        modal.fieldCount = 5;
        modal.labels[0] = "Robot ID (e.g. RB07):";
        modal.labels[1] = "Type (Picker / Carrier / Heavy-duty):";
        modal.values[1] = "Carrier";
        modal.labels[2] = "Start Location ID (e.g. L01):";
        modal.values[2] = selectedLoc1.empty() ? "L01" : selectedLoc1;
        modal.labels[3] = "Battery Level (0 - 100):";
        modal.values[3] = "100";
        modal.labels[4] = "Max Capacity (kg):";
        modal.values[4] = "25";
    } else {
        modal.modalType = VM_NONE;
        modal.fieldCount = 0;
    }
}

void Visualizer::submitModal(WarehouseSystem& sys) {
    bool hadModal = (modal.modalType != VM_NONE);
    if (modal.modalType == VM_ADD_LOC) {
        string lid = Utils::toUpper(Utils::trim(modal.values[0]));
        string typ = Utils::toUpper(Utils::trim(modal.values[1]));
        string nm = Utils::trim(modal.values[2]);
        if (!sys.getGraph().addLocationFromInput(lid, typ, nm)) {
            setStatus("Invalid Location ID, Type, duplicate ID, or empty name.", true);
            playUiSound(2);
            return;
        }
        rebuildNodeLayout(sys.getGraph());
        fitCameraToWorld();
        addFlashLocation(lid, COL_PACK_GREEN, "ADDED " + lid);
        setStatus("Added location " + lid + " (" + typ + ").");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_ADD_EDGE) {
        string l1 = Utils::toUpper(Utils::trim(modal.values[0]));
        string l2 = Utils::toUpper(Utils::trim(modal.values[1]));
        int dist = 0;
        if (!Utils::tryParseInt(Utils::trim(modal.values[2]), dist) || dist <= 0) {
            setStatus("Distance must be a positive integer.", true);
            playUiSound(2);
            return;
        }
        if (!sys.getGraph().addPathway(l1, l2, dist, true)) {
            setStatus("Failed to add pathway (check IDs or duplicate edge).", true);
            playUiSound(2);
            return;
        }
        addFlashEdge(l1, l2, COL_PACK_GREEN, "NEW");
        setStatus("Added pathway " + l1 + " <-> " + l2 + " (dist " + to_string(dist) + ").");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_UPDATE_STOCK) {
        string pid = Utils::toUpper(Utils::trim(modal.values[0]));
        string rk = Utils::toUpper(Utils::trim(modal.values[1]));
        int qty = 0;
        if (!Utils::tryParseInt(Utils::trim(modal.values[2]), qty) || qty < 0) {
            setStatus("Quantity must be an integer >= 0.", true);
            playUiSound(2);
            return;
        }
        int oldQty = 0;
        if (!sys.getInventory().updateRackQuantity(pid, rk, qty, oldQty)) {
            setStatus("Check product/rack IDs or reserved stock minimum.", true);
            playUiSound(2);
            return;
        }
        sys.getUndoStack().pushQuantityUpdate(pid, rk, oldQty, qty);
        string rkLoc = sys.getGraph().getRackLocation(rk);
        if (!rkLoc.empty()) {
            addFlashLocation(rkLoc, COL_ROUTE_INDIGO, rk + ":" + to_string(qty));
        }
        setStatus("Updated " + pid + " @ " + rk + " (" + to_string(oldQty) + " -> " + to_string(qty) + ").");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_INSERT_PRODUCT) {
        string pid = Utils::toUpper(Utils::trim(modal.values[0]));
        string nm = Utils::trim(modal.values[1]);
        double wt = 0.0;
        int rl = 0;
        if (!Utils::tryParseDouble(Utils::trim(modal.values[2]), wt) || wt <= 0.0) {
            setStatus("Unit weight must be > 0.", true);
            playUiSound(2);
            return;
        }
        if (!Utils::tryParseInt(Utils::trim(modal.values[3]), rl) || rl < 0) {
            setStatus("Reorder level must be >= 0.", true);
            playUiSound(2);
            return;
        }
        if (!sys.getInventory().insertProduct(pid, nm, wt, rl)) {
            setStatus("Invalid/duplicate Product ID (P###) or empty name.", true);
            playUiSound(2);
            return;
        }
        setStatus("Inserted product " + pid + " (" + nm + ") into AVL inventory.");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_ADD_RACK_ENTRY) {
        string pid = Utils::toUpper(Utils::trim(modal.values[0]));
        string rk = Utils::toUpper(Utils::trim(modal.values[1]));
        int qty = 0;
        if (!Utils::tryParseInt(Utils::trim(modal.values[2]), qty) || qty < 0) {
            setStatus("Initial quantity must be >= 0.", true);
            playUiSound(2);
            return;
        }
        if (!sys.getInventory().addRackEntry(pid, rk, qty, sys.getGraph())) {
            setStatus("Check product/rack existence or duplicate rack entry.", true);
            playUiSound(2);
            return;
        }
        string rkLoc = sys.getGraph().getRackLocation(rk);
        if (!rkLoc.empty()) {
            addFlashLocation(rkLoc, COL_PACK_GREEN, rk + "+" + pid);
        }
        setStatus("Added rack entry " + rk + " for " + pid + " (qty " + to_string(qty) + ").");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_CREATE_ORDER) {
        string oid = Utils::toUpper(Utils::trim(modal.values[0]));
        string cid = Utils::toUpper(Utils::trim(modal.values[1]));
        string itemsRaw = Utils::trim(modal.values[2]);
        if (!Utils::isValidOrderId(oid) || sys.getOrderManager().searchOrder(oid) != nullptr) {
            setStatus("Invalid or duplicate Order ID (expected O + digits).", true);
            playUiSound(2);
            return;
        }
        if (!Utils::isValidCustomerId(cid)) {
            setStatus("Invalid Customer ID (expected CU + digits).", true);
            playUiSound(2);
            return;
        }
        if (itemsRaw.empty()) {
            setStatus("Enter at least one item as ProductID:Qty.", true);
            playUiSound(2);
            return;
        }

        const int MAX_ITEM_TOKENS = 20;
        string tokens[MAX_ITEM_TOKENS];
        int tokCount = Utils::splitString(itemsRaw, ',', tokens, MAX_ITEM_TOKENS);
        string pids[MAX_ITEM_TOKENS];
        int qtys[MAX_ITEM_TOKENS];
        int validItems = 0;

        for (int i = 0; i < tokCount; ++i) {
            string pairParts[2];
            int pCnt = Utils::splitString(Utils::trim(tokens[i]), ':', pairParts, 2);
            if (pCnt != 2) {
                setStatus("Use format ProductID:Qty separated by commas.", true);
                playUiSound(2);
                return;
            }
            string pid = Utils::toUpper(Utils::trim(pairParts[0]));
            int q = 0;
            if (!Utils::tryParseInt(Utils::trim(pairParts[1]), q) || q <= 0 ||
                sys.getInventory().searchProduct(pid) == nullptr) {
                setStatus("Unknown product or invalid quantity in item '" + tokens[i] + "'.", true);
                playUiSound(2);
                return;
            }
            pids[validItems] = pid;
            qtys[validItems] = q;
            ++validItems;
        }

        Order* ord = sys.getOrderManager().createOrder(oid, cid);
        if (ord == nullptr) {
            setStatus("Could not create order.", true);
            playUiSound(2);
            return;
        }
        for (int i = 0; i < validItems; ++i) {
            sys.getOrderManager().addProductToOrder(oid, pids[i], qtys[i], sys.getInventory());
        }
        selectedOrderId = oid;
        setStatus("Created customer order " + oid + " (" + cid + ") in FCFS queue.");
        modal.modalType = VM_NONE;
    } else if (modal.modalType == VM_REGISTER_ROBOT) {
        string rid = Utils::toUpper(Utils::trim(modal.values[0]));
        string tp = Utils::trim(modal.values[1]);
        string lid = Utils::toUpper(Utils::trim(modal.values[2]));
        double bat = 0.0;
        double cap = 0.0;
        if (!Utils::tryParseDouble(Utils::trim(modal.values[3]), bat)) {
            setStatus("Invalid battery level.", true);
            playUiSound(2);
            return;
        }
        if (!Utils::tryParseDouble(Utils::trim(modal.values[4]), cap)) {
            setStatus("Invalid capacity (kg).", true);
            playUiSound(2);
            return;
        }
        if (!sys.getFleet().registerRobot(rid, tp, lid, bat, cap, ROBOT_AVAILABLE, sys.getGraph())) {
            setStatus("Check Robot ID (RB##), type, location, battery, or capacity range.", true);
            playUiSound(2);
            return;
        }
        selectedRobotId = rid;
        addFlashLocation(lid, COL_PICKER, rid);
        setStatus("Registered robot " + rid + " at " + lid + ".");
        modal.modalType = VM_NONE;
    }
    if (hadModal && modal.modalType == VM_NONE) {
        playUiSound(1);
    }
}

void Visualizer::tryPlanNextOrder(WarehouseSystem& sys, OrderQueueNode* startNode, bool allowPartial) {
    if (tripAnimActive) {
        setStatus("Wait for the current trip animation to finish before planning.", true);
        playUiSound(2);
        return;
    }

    if (previewPlan != nullptr) {
        delete previewPlan;
        previewPlan = nullptr;
        previewOrder = nullptr;
    }
    Order* prevShortage = shortageOrder;
    awaitingShortageChoice = false;
    shortageOrder = nullptr;

    Order* target = nullptr;
    if (startNode != nullptr && startNode->order != nullptr && startNode->order->status == ORDER_PENDING) {
        target = startNode->order;
    } else if (allowPartial && prevShortage != nullptr && prevShortage->status == ORDER_PENDING) {
        target = prevShortage;
    } else {
        const OrderQueueNode* qFront = sys.getOrderManager().getPendingQueue().getFrontNode();
        if (qFront != nullptr) {
            target = qFront->order;
        }
    }
    if (target == nullptr) {
        setStatus("No pending orders in FCFS queue to plan.", true);
        playUiSound(2);
        return;
    }

    selectedOrderId = target->orderId;
    bool anyAvail = false;
    bool fullAvail = PickingPlanner::checkOrderStockAcrossFleet(
        target, sys.getGraph(), sys.getInventory(), sys.getFleet(), anyAvail, false);

    if (!anyAvail) {
        setStatus("No available stock reachable for order " + target->orderId + ".", true);
        playUiSound(2);
        return;
    }
    if (!fullAvail && !allowPartial) {
        shortageOrder = target;
        awaitingShortageChoice = true;
        setStatus("Stock shortage on " + target->orderId + ": choose Reserve Partial or Skip.");
        playUiSound(0);
        return;
    }

    string diag;
    PickingPlan* plan = PickingPlanner::selectBestPlanForOrder(
        target, sys.getGraph(), sys.getInventory(), sys.getFleet(), allowPartial, diag);
    if (plan == nullptr) {
        setStatus("Failed to plan " + target->orderId + ": " + diag, true);
        playUiSound(2);
        return;
    }

    previewPlan = plan;
    previewOrder = target;
    selectedRobotId = plan->robotId;
    setStatus("Preview ready: " + target->orderId + " -> " + plan->robotId + ". Click Confirm & Reserve.");
    playUiSound(1);
}

void Visualizer::handleAction(WarehouseSystem& sys, int code, const string& payload) {
    if (code == VA_START_PROGRAM) {
        playUiSound(0);
        hamburgerOpen = false;
        avlOverlayOpen = false;
        optionsNotice = "";
        currentScreen = VS_DASHBOARD;
        return;
    }
    if (code == VA_OPEN_OPTIONS) {
        playUiSound(0);
        if (currentScreen != VS_OPTIONS) {
            returnScreen = currentScreen;
        }
        hamburgerOpen = false;
        avlOverlayOpen = false;
        optionsNotice = "";
        currentScreen = VS_OPTIONS;
        return;
    }
    if (code == VA_OPTIONS_BACK) {
        playUiSound(0);
        optionsNotice = "";
        currentScreen = (returnScreen == VS_OPTIONS) ? VS_TITLE : returnScreen;
        return;
    }
    if (code == VA_TOGGLE_ANIMATIONS) {
        playUiSound(0);
        animationsEnabled = !animationsEnabled;
        if (!animationsEnabled) {
            if (pathAnimActive && pathAnimRoute.pathLength > 1) {
                pathAnimEdgeProgress = static_cast<float>(pathAnimRoute.pathLength - 1);
            }
            if (tripAnimActive) {
                finishTripExecutionNow(sys);
            }
            chargeSlideActive = false;
        } else if (speedMode == 2) {
            speedMode = 0;
        }
        return;
    }
    if (code == VA_TOGGLE_SOUND) {
        soundEnabled = !soundEnabled;
        if (soundEnabled) {
            optionsNotice = "Sound enabled.";
            playUiSound(0);
        } else {
            #ifdef _WIN32
            PlaySoundA(nullptr, nullptr, 0);
            #endif
            optionsNotice = "Sound is now OFF.";
        }
        return;
    }
    if (code == VA_TEST_SOUND) {
        if (!soundEnabled) {
            optionsNotice = "Sound is OFF - toggle UI Sound Feedback ON first.";
        } else {
            playUiSound(1);
            optionsNotice = "Played preview chime.";
        }
        return;
    }

    if (code == VA_TOGGLE_MENU) {
        playUiSound(0);
        hamburgerOpen = !hamburgerOpen;
        return;
    }
    if (code == VA_VIEW_AVL) {
        playUiSound(0);
        hamburgerOpen = false;
        avlOverlayOpen = true;
        return;
    }
    if (code == VA_CLOSE_AVL) {
        playUiSound(0);
        avlOverlayOpen = false;
        return;
    }
    if (code == VA_OPEN_MODAL) {
        playUiSound(0);
        int mt = 0;
        if (Utils::tryParseInt(payload, mt)) {
            openModal(mt);
        }
        return;
    }

    // Close drawer automatically whenever a menu item triggers an action
    hamburgerOpen = false;

    if (code == VA_BFS) {
        if (selectedLoc1.empty() || selectedLoc2.empty()) {
            setStatus("Click two map nodes to select start and destination first.", true);
            playUiSound(2);
            return;
        }
        RouteResult route = sys.getGraph().findUnweightedPathBFS(selectedLoc1, selectedLoc2);
        if (route.reachable) {
            int hops = (route.pathLength > 0) ? (route.pathLength - 1) : 0;
            startPathAnimation(route, true);
            setStatus("BFS (" + to_string(hops) + " hops, Dist " + to_string(route.totalDistance) +
                      "): " + formatRouteSequence(route));
            playUiSound(1);
        } else {
            pathAnimActive = false;
            setStatus("BFS: " + selectedLoc1 + " and " + selectedLoc2 + " are NOT connected.", true);
            playUiSound(2);
        }
    } else if (code == VA_DIJKSTRA) {
        if (selectedLoc1.empty() || selectedLoc2.empty()) {
            setStatus("Click two map nodes to select start and destination first.", true);
            playUiSound(2);
            return;
        }
        RouteResult route = sys.getGraph().findShortestRouteDijkstra(selectedLoc1, selectedLoc2);
        if (route.reachable) {
            startPathAnimation(route, false);
            setStatus("Dijkstra (Dist " + to_string(route.totalDistance) + "): " + formatRouteSequence(route));
            playUiSound(1);
        } else {
            pathAnimActive = false;
            setStatus("Dijkstra: No open path between " + selectedLoc1 + " and " + selectedLoc2 + ".", true);
            playUiSound(2);
        }
    } else if (code == VA_PLAN_ORDER) {
        tryPlanNextOrder(sys, nullptr, false);
    } else if (code == VA_PARTIAL_YES) {
        if (awaitingShortageChoice && shortageOrder != nullptr) {
            selectedOrderId = shortageOrder->orderId;
            tryPlanNextOrder(sys, nullptr, true);
        }
    } else if (code == VA_PARTIAL_SKIP) {
        awaitingShortageChoice = false;
        if (shortageOrder != nullptr) {
            const OrderQueueNode* qn = sys.getOrderManager().getPendingQueue().getFrontNode();
            while (qn != nullptr && qn->order != shortageOrder) {
                qn = qn->next;
            }
            if (qn != nullptr && qn->next != nullptr) {
                tryPlanNextOrder(sys, qn->next, false);
                return;
            }
        }
        shortageOrder = nullptr;
        setStatus("Skipped partial order.");
        playUiSound(0);
    } else if (code == VA_CONFIRM_PLAN) {
        if (previewPlan != nullptr && previewOrder != nullptr) {
            Order* ord = previewOrder;
            PickingPlan* plan = previewPlan;
            if (PickingPlanner::commitPlanAssignment(ord, plan, sys.getInventory(), sys.getFleet(), sys.getOrderManager())) {
                previewPlan = nullptr;
                previewOrder = nullptr;
                setStatus("Reserved & assigned " + ord->orderId + " to Robot " + plan->robotId + ".");
                playUiSound(1);
            } else {
                delete previewPlan;
                previewPlan = nullptr;
                previewOrder = nullptr;
                setStatus("Failed to commit plan reservation.", true);
                playUiSound(2);
            }
        }
    } else if (code == VA_DISCARD_PLAN) {
        delete previewPlan;
        previewPlan = nullptr;
        previewOrder = nullptr;
        setStatus("Discarded picking plan preview.");
        playUiSound(0);
    } else if (code == VA_EXEC_TRIP) {
        if (tripAnimActive) {
            finishTripExecutionNow(sys);
            return;
        }
        Order* target = nullptr;
        if (!selectedOrderId.empty()) {
            target = sys.getOrderManager().searchOrder(selectedOrderId);
        }
        if (target == nullptr || target->activePlan == nullptr) {
            Order* curr = sys.getOrderManager().getOrdersHead();
            while (curr != nullptr) {
                if (curr->activePlan != nullptr && curr->activePlan->getNextUnexecutedTrip() != nullptr) {
                    target = curr;
                    selectedOrderId = curr->orderId;
                    break;
                }
                curr = curr->next;
            }
        }
        if (startTripAnimation(sys, target) && animationsEnabled && speedMode != 2) {
            playUiSound(0);
        }
    } else if (code == VA_SPEED_TOGGLE) {
        playUiSound(0);
        if (!animationsEnabled) {
            animationsEnabled = true;
            speedMode = 0;
            setStatus("Animations re-enabled: 1x (Normal).");
        } else {
            speedMode = (speedMode + 1) % 3;
            if (speedMode == 0) setStatus("Animation speed: 1x (Normal).");
            else if (speedMode == 1) setStatus("Animation speed: 2x (Fast).");
            else setStatus("Animation speed: Skip (Instant).");
        }
    } else if (code == VA_CHARGE_ROBOT) {
        string rid = selectedRobotId;
        if (rid.empty()) {
            RobotListNode* rn = sys.getFleet().getHead();
            while (rn != nullptr) {
                if (rn->robot->needsCharging() && rn->robot->getStatus() == ROBOT_AVAILABLE) {
                    rid = rn->robot->getId();
                    selectedRobotId = rid;
                    break;
                }
                rn = rn->next;
            }
        }
        if (rid.empty()) {
            setStatus("Select a robot from Fleet Status to send to charging.", true);
            playUiSound(2);
            return;
        }
        Robot* r = sys.getFleet().findRobot(rid);
        float startX = 0.0f, startY = 0.0f;
        if (r != nullptr) {
            findNodeScreenPos(r->getCurrentLocation(), startX, startY);
        }
        if (sys.getChargingManager().sendRobotToCharge(rid, sys.getGraph(), sys.getFleet())) {
            if (r != nullptr && r->getStatus() == ROBOT_CHARGING) {
                const ChargingStation* st = sys.getChargingManager().getStationsHead();
                while (st != nullptr) {
                    int sIdx = st->findRobotSlotIndex(rid);
                    if (sIdx >= 0) {
                        float sx = 0.0f, sy = 0.0f;
                        if (findNodeScreenPos(st->locationId, sx, sy)) {
                            chargeSlideActive = true;
                            chargeSlideT = 0.0f;
                            chargeSlideRobotId = rid;
                            chargeSlideStart = sf::Vector2f(startX, startY);
                            chargeSlideEnd = sf::Vector2f(sx + 48.0f + static_cast<float>(sIdx) * 56.0f + 25.0f, sy);
                        }
                        break;
                    }
                    st = st->next;
                }
                setStatus("Robot " + rid + " assigned directly to charging slot.");
            } else {
                setStatus("All slots busy: Robot " + rid + " added to FIFO waiting queue.");
            }
            playUiSound(1);
        } else {
            setStatus("Cannot send " + rid + " to charge (check status or reachable charger).", true);
            playUiSound(2);
        }
    } else if (code == VA_FINISH_CHARGE) {
        string rid = selectedRobotId;
        Robot* sel = rid.empty() ? nullptr : sys.getFleet().findRobot(rid);
        if (sel == nullptr || sel->getStatus() != ROBOT_CHARGING) {
            rid = "";
            const ChargingStation* st = sys.getChargingManager().getStationsHead();
            while (st != nullptr && rid.empty()) {
                for (int k = 0; k < st->totalSlots; ++k) {
                    if (!st->slots[k].empty()) {
                        rid = st->slots[k];
                        break;
                    }
                }
                st = st->next;
            }
        }
        if (rid.empty()) {
            setStatus("No robot is currently occupying a charging slot.", true);
            playUiSound(2);
            return;
        }
        if (sys.getChargingManager().completeChargingForRobot(rid, sys.getGraph(), sys.getFleet())) {
            Robot* finished = sys.getFleet().findRobot(rid);
            if (finished != nullptr) {
                float px = 0.0f, py = 0.0f;
                if (findNodeScreenPos(finished->getCurrentLocation(), px, py)) {
                    addFloatingPopup("100% Charged!", px, py - 24.0f, COL_PACK_GREEN, 1.8f);
                    addFlashLocation(finished->getCurrentLocation(), COL_PACK_GREEN, "CHARGED");
                }
            }
            setStatus("Completed charging for " + rid + " (promoted next waiting robot if queued).");
            playUiSound(1);
        } else {
            setStatus("Failed to complete charging for " + rid + ".", true);
            playUiSound(2);
        }
    } else if (code == VA_UNDO_TOP) {
        const UndoRecord* topRec = sys.getUndoStack().getTopNode();
        if (topRec == nullptr) {
            setStatus("Undo stack is empty.", true);
            playUiSound(2);
            return;
        }
        UndoOperationType tp = topRec->type;
        string l1 = topRec->locId1;
        string l2 = topRec->locId2;
        string rk = topRec->rackId;
        string rb = topRec->robotId;

        if (sys.getUndoStack().undoTop(sys.getGraph(), sys.getInventory(), sys.getFleet())) {
            if (tp == OP_BLOCK_PATHWAY) {
                addFlashEdge(l1, l2, COL_PACK_GREEN, "UNDONE");
            } else if (tp == OP_QUANTITY_UPDATE) {
                string rLoc = sys.getGraph().getRackLocation(rk);
                if (!rLoc.empty()) addFlashLocation(rLoc, COL_PACK_GREEN, "RESTORED");
            } else if (tp == OP_MAINTENANCE_CHANGE) {
                Robot* r = sys.getFleet().findRobot(rb);
                if (r != nullptr) addFlashLocation(r->getCurrentLocation(), COL_PACK_GREEN, rb + " RESTORED");
            }
            setStatus("Undid top administrative operation.");
            playUiSound(1);
        } else {
            setStatus("Top undo entry rejected (validation constraint failed).", true);
            playUiSound(2);
        }
    } else if (code == VA_BLOCK_EDGE) {
        if (selectedLoc1.empty() || selectedLoc2.empty()) {
            setStatus("Click two adjacent nodes first to block the pathway between them.", true);
            playUiSound(2);
            return;
        }
        if (sys.getGraph().blockPathway(selectedLoc1, selectedLoc2)) {
            sys.getUndoStack().pushBlockPathway(selectedLoc1, selectedLoc2, "OPEN");
            addFlashEdge(selectedLoc1, selectedLoc2, COL_EDGE_BLOCKED, "BLOCKED");
            setStatus("Blocked pathway " + selectedLoc1 + " <-> " + selectedLoc2 + " (undoable).");
            playUiSound(1);
        } else {
            setStatus("Could not block pathway (check it exists and is OPEN).", true);
            playUiSound(2);
        }
    } else if (code == VA_REOPEN_EDGE) {
        if (selectedLoc1.empty() || selectedLoc2.empty()) {
            setStatus("Click two adjacent nodes first to reopen the pathway between them.", true);
            playUiSound(2);
            return;
        }
        if (sys.getGraph().reopenPathway(selectedLoc1, selectedLoc2)) {
            addFlashEdge(selectedLoc1, selectedLoc2, COL_PACK_GREEN, "OPEN");
            setStatus("Reopened pathway " + selectedLoc1 + " <-> " + selectedLoc2 + ".");
            playUiSound(1);
        } else {
            setStatus("Could not reopen pathway (check it exists and is BLOCKED).", true);
            playUiSound(2);
        }
    } else if (code == VA_REMOVE_EDGE) {
        if (selectedLoc1.empty() || selectedLoc2.empty()) {
            setStatus("Click two adjacent nodes first to remove the pathway.", true);
            playUiSound(2);
            return;
        }
        if (sys.getGraph().removePathway(selectedLoc1, selectedLoc2)) {
            setStatus("Removed pathway " + selectedLoc1 + " <-> " + selectedLoc2 + ".");
            playUiSound(1);
        } else {
            setStatus("No pathway exists between " + selectedLoc1 + " and " + selectedLoc2 + ".", true);
            playUiSound(2);
        }
    } else if (code == VA_TOGGLE_MAINT) {
        if (selectedRobotId.empty()) {
            setStatus("Select a robot in Fleet Status first to toggle maintenance.", true);
            playUiSound(2);
            return;
        }
        Robot* r = sys.getFleet().findRobot(selectedRobotId);
        if (r == nullptr) {
            setStatus("Selected robot not found.", true);
            playUiSound(2);
            return;
        }
        string oldSt;
        if (r->getStatus() == ROBOT_UNAVAILABLE) {
            if (sys.getFleet().returnFromMaintenance(selectedRobotId, oldSt)) {
                sys.getUndoStack().pushMaintenanceChange(selectedRobotId, oldSt);
                addFlashLocation(r->getCurrentLocation(), COL_PACK_GREEN, selectedRobotId + " AVAIL");
                setStatus("Returned " + selectedRobotId + " from maintenance.");
                playUiSound(1);
            } else {
                setStatus("Cannot return " + selectedRobotId + " from maintenance.", true);
                playUiSound(2);
            }
        } else {
            if (sys.getFleet().setMaintenanceUnavailable(selectedRobotId, oldSt)) {
                sys.getUndoStack().pushMaintenanceChange(selectedRobotId, oldSt);
                addFlashLocation(r->getCurrentLocation(), COL_EDGE_BLOCKED, selectedRobotId + " MAINT");
                setStatus("Marked " + selectedRobotId + " Unavailable for maintenance (undoable).");
                playUiSound(1);
            } else {
                setStatus("Cannot mark " + selectedRobotId + " Unavailable while busy/charging.", true);
                playUiSound(2);
            }
        }
    } else if (code == VA_RECALC_ROUTE) {
        Order* ord = selectedOrderId.empty() ? nullptr : sys.getOrderManager().searchOrder(selectedOrderId);
        if (ord == nullptr || ord->activePlan == nullptr) {
            setStatus("Select an assigned order with an active plan to recalculate routes.", true);
            playUiSound(2);
            return;
        }
        if (ord->status == ORDER_COMPLETED || ord->activePlan->getNextUnexecutedTrip() == nullptr) {
            setStatus("Cannot recalculate routes for completed order " + ord->orderId + ".", true);
            playUiSound(2);
            return;
        }
        if (PickingPlanner::recalculateRoutes(ord, sys.getGraph(), sys.getFleet())) {
            setStatus("Recalculated open shortest routes for " + ord->orderId + ".");
            playUiSound(1);
        } else {
            setStatus("Recalculation failed (path blocked or battery insufficient).", true);
            playUiSound(2);
        }
    } else if (code == VA_CANCEL_ASSIGN) {
        Order* ord = selectedOrderId.empty() ? nullptr : sys.getOrderManager().searchOrder(selectedOrderId);
        if (ord == nullptr || ord->activePlan == nullptr) {
            setStatus("Select an assigned order to cancel its assignment.", true);
            playUiSound(2);
            return;
        }
        if (ord->status == ORDER_COMPLETED || ord->activePlan->getNextUnexecutedTrip() == nullptr) {
            setStatus("Cannot cancel completed order " + ord->orderId + ".", true);
            playUiSound(2);
            return;
        }
        if (PickingPlanner::cancelAssignment(ord, sys.getInventory(), sys.getFleet(), sys.getOrderManager())) {
            setStatus("Cancelled assignment for " + ord->orderId + " and restored uncollected stock.");
            playUiSound(1);
        } else {
            setStatus("Failed to cancel assignment.", true);
            playUiSound(2);
        }
    } else if (code == VA_RELOAD) {
        delete previewPlan;
        previewPlan = nullptr;
        previewOrder = nullptr;
        shortageOrder = nullptr;
        awaitingShortageChoice = false;
        tripAnimActive = false;
        tripAnimOrder = nullptr;
        clearTripWaypoints();
        pathAnimActive = false;
        chargeSlideActive = false;
        sys.loadAllData();
        rebuildNodeLayout(sys.getGraph());
        fitCameraToWorld();
        selectedLoc1 = "";
        selectedLoc2 = "";
        selectedRobotId = "";
        selectedOrderId = "";
        setStatus("Reloaded all external .txt data files.");
        playUiSound(1);
    } else if (code == VA_SWITCH_CONSOLE) {
        switchToConsoleRequested = true;
        window.close();
    } else if (code == VA_CLOSE) {
        switchToConsoleRequested = false;
        window.close();
    } else if (code == VA_ZOOM_IN) {
        zoomLevel *= 1.15f;
        if (zoomLevel > 2.2f) zoomLevel = 2.2f;
        applyMapView();
        playUiSound(0);
    } else if (code == VA_ZOOM_OUT) {
        zoomLevel /= 1.15f;
        if (zoomLevel < 0.35f) zoomLevel = 0.35f;
        applyMapView();
        playUiSound(0);
    } else if (code == VA_FIT_VIEW) {
        fitCameraToWorld();
        playUiSound(0);
    } else if (code == VA_SCROLL_UP) {
        camCenter.y -= 75.0f;
        clampCamera();
        playUiSound(0);
    } else if (code == VA_SCROLL_DOWN) {
        camCenter.y += 75.0f;
        clampCamera();
        playUiSound(0);
    } else if (code == VA_SEL_ROBOT) {
        selectedRobotId = payload;
        setStatus("Selected Robot " + selectedRobotId + ".");
        playUiSound(0);
    } else if (code == VA_SEL_ORDER) {
        selectedOrderId = payload;
        setStatus("Selected Order " + selectedOrderId + ".");
        playUiSound(0);
    } else if (code == VA_MODAL_FIELD) {
        int idx = 0;
        if (Utils::tryParseInt(payload, idx) && idx >= 0 && idx < modal.fieldCount) {
            modal.activeField = idx;
            playUiSound(0);
        }
    } else if (code == VA_MODAL_SUBMIT) {
        submitModal(sys);
    } else if (code == VA_MODAL_CANCEL) {
        modal.modalType = VM_NONE;
        setStatus("Modal closed.", false);
        playUiSound(0);
    }
}

void Visualizer::handleMouseDown(WarehouseSystem& sys, sf::Vector2i pixelPos, sf::Mouse::Button btn) {
    sf::Vector2f pt(static_cast<float>(pixelPos.x), static_cast<float>(pixelPos.y));
    lastMousePixel = pixelPos;

    if (btn == sf::Mouse::Right) {
        if (currentScreen == VS_DASHBOARD && mapViewportRect.contains(pt) &&
            modal.modalType == VM_NONE && !avlOverlayOpen) {
            draggingMap = true;
        }
        return;
    }

    if (btn != sf::Mouse::Left) {
        return;
    }

    // Starter & Options screens route clicks strictly to their registered screen controls
    if (currentScreen != VS_DASHBOARD) {
        for (int i = regionCount - 1; i >= 0; --i) {
            if (regions[i].bounds.contains(pt)) {
                handleAction(sys, regions[i].actionCode, regions[i].payload);
                return;
            }
        }
        return;
    }

    // When modal dialog is open, only modal controls receive clicks
    if (modal.modalType != VM_NONE) {
        for (int i = regionCount - 1; i >= 0; --i) {
            if ((regions[i].actionCode == VA_MODAL_FIELD ||
                 regions[i].actionCode == VA_MODAL_SUBMIT ||
                 regions[i].actionCode == VA_MODAL_CANCEL) &&
                regions[i].bounds.contains(pt)) {
                handleAction(sys, regions[i].actionCode, regions[i].payload);
                return;
            }
        }
        return;
    }

    // When AVL tree overlay is open, handle Close or clicking outside card
    if (avlOverlayOpen) {
        for (int i = regionCount - 1; i >= 0; --i) {
            if (regions[i].actionCode == VA_CLOSE_AVL && regions[i].bounds.contains(pt)) {
                handleAction(sys, VA_CLOSE_AVL, "");
                return;
            }
        }
        sf::FloatRect avlCard(60.0f, 52.0f, 1280.0f, 696.0f);
        if (!avlCard.contains(pt)) {
            avlOverlayOpen = false;
        }
        return;
    }

    // Check scrollbar thumb / track dragging first
    if (vertScrollTrack.contains(pt)) {
        draggingVertThumb = true;
        return;
    }
    if (horizScrollTrack.contains(pt)) {
        draggingHorizThumb = true;
        return;
    }

    // Scan registered UI regions backwards so floating drawer/overlays get priority
    for (int i = regionCount - 1; i >= 0; --i) {
        if (regions[i].bounds.contains(pt)) {
            handleAction(sys, regions[i].actionCode, regions[i].payload);
            return;
        }
    }

    // Clicking outside open 3-bar drawer closes it without disturbing the map behind it
    if (hamburgerOpen) {
        sf::FloatRect drawerRect(12.0f, 60.0f, 276.0f, 556.0f);
        if (!drawerRect.contains(pt)) {
            hamburgerOpen = false;
        }
        return;
    }

    // Map canvas clicks: check location node hit testing before starting drag-pan
    if (mapViewportRect.contains(pt)) {
        sf::Vector2f worldPt = window.mapPixelToCoords(pixelPos, mapView);
        for (int i = 0; i < nodeCoordCount; ++i) {
            float dx = worldPt.x - nodeCoords[i].x;
            float dy = worldPt.y - nodeCoords[i].y;
            if ((dx * dx + dy * dy) <= 29.0f * 29.0f) {
                const string& clickedId = nodeCoords[i].locationId;
                sf::Color waveCol = COL_ACCENT_INDIGO;
                if (nodeCoords[i].zoneType == LOC_PACKING) {
                    waveCol = COL_ROUTE_BFS;
                } else if (nodeCoords[i].zoneType == LOC_CHARGING) {
                    waveCol = COL_CHARGE_AMBER;
                }
                if (animationsEnabled) {
                    addNodePopWave(clickedId, waveCol, 0.85f);
                }
                playUiSound(0);

                if (selectedLoc1.empty() || (!selectedLoc1.empty() && !selectedLoc2.empty())) {
                    selectedLoc1 = clickedId;
                    selectedLoc2 = "";
                    setStatus("Selected " + selectedLoc1 + " | Neighbors: " +
                              buildNeighborsSummary(sys.getGraph(), selectedLoc1));
                } else if (clickedId != selectedLoc1) {
                    selectedLoc2 = clickedId;
                    PathwayEdge* direct = findDirectEdgeBetween(sys.getGraph(), selectedLoc1, selectedLoc2);
                    if (direct != nullptr) {
                        string stTag = direct->isOpen ? "OPEN" : "BLOCKED";
                        setStatus("Selected " + selectedLoc1 + " -> " + selectedLoc2 + " [" + stTag +
                                  ", dist " + to_string(direct->distance) + "] | Block/Reopen or BFS/Dijkstra.");
                    } else {
                        setStatus("Selected pair: " + selectedLoc1 + " -> " + selectedLoc2 +
                                  " | Click BFS or Dijkstra to trace route.");
                    }
                } else {
                    setStatus("Selected " + selectedLoc1 + " | Neighbors: " +
                              buildNeighborsSummary(sys.getGraph(), selectedLoc1));
                }
                return;
            }
        }
        draggingMap = true;
    }
}

void Visualizer::handleMouseMove(sf::Vector2i pixelPos) {
    sf::Vector2i diff = pixelPos - lastMousePixel;
    lastMousePixel = pixelPos;

    if (draggingMap) {
        camCenter.x -= static_cast<float>(diff.x) / zoomLevel;
        camCenter.y -= static_cast<float>(diff.y) / zoomLevel;
        clampCamera();
    } else if (draggingVertThumb) {
        float viewH = mapViewportRect.height / zoomLevel;
        float totalH = (worldMaxY - worldMinY) + 80.0f;
        if (totalH > viewH) {
            sf::FloatRect thumb = getVertThumbRect();
            float avail = vertScrollTrack.height - thumb.height;
            if (avail > 1.0f) {
                float maxRange = totalH - viewH;
                camCenter.y += (static_cast<float>(diff.y) / avail) * maxRange;
                clampCamera();
            }
        }
    } else if (draggingHorizThumb) {
        float viewW = mapViewportRect.width / zoomLevel;
        float totalW = (worldMaxX - worldMinX) + 80.0f;
        if (totalW > viewW) {
            sf::FloatRect thumb = getHorizThumbRect();
            float avail = horizScrollTrack.width - thumb.width;
            if (avail > 1.0f) {
                float maxRange = totalW - viewW;
                camCenter.x += (static_cast<float>(diff.x) / avail) * maxRange;
                clampCamera();
            }
        }
    }
}

void Visualizer::handleMouseUp() {
    draggingMap = false;
    draggingVertThumb = false;
    draggingHorizThumb = false;
}

void Visualizer::handleMouseWheel(sf::Vector2i pixelPos, float delta, bool shiftDown) {
    if (currentScreen != VS_DASHBOARD || modal.modalType != VM_NONE || avlOverlayOpen) {
        return;
    }
    sf::Vector2f pt(static_cast<float>(pixelPos.x), static_cast<float>(pixelPos.y));
    if (!mapViewportRect.contains(pt)) {
        return;
    }

    if (shiftDown) {
        camCenter.x -= (delta * 65.0f) / zoomLevel;
        clampCamera();
        return;
    }

    sf::Vector2f beforeWorld = window.mapPixelToCoords(pixelPos, mapView);
    if (delta > 0.0f) {
        zoomLevel *= 1.12f;
    } else if (delta < 0.0f) {
        zoomLevel /= 1.12f;
    }
    if (zoomLevel < 0.35f) zoomLevel = 0.35f;
    if (zoomLevel > 2.2f) zoomLevel = 2.2f;

    applyMapView();
    sf::Vector2f afterWorld = window.mapPixelToCoords(pixelPos, mapView);
    camCenter += (beforeWorld - afterWorld);
    applyMapView();
}

bool Visualizer::runInteractive(WarehouseSystem& sys, bool showTitleScreen) {
    switchToConsoleRequested = false;
    hamburgerOpen = false;
    avlOverlayOpen = false;
    currentScreen = showTitleScreen ? VS_TITLE : VS_DASHBOARD;
    returnScreen = currentScreen;
    optionsNotice = "";

    initWindowAndFont();
    if (nodeCoordCount != sys.getGraph().getLocationCount()) {
        rebuildNodeLayout(sys.getGraph());
        fitCameraToWorld();
    }

    sf::Clock frameClock;
    while (window.isOpen()) {
        float dt = frameClock.restart().asSeconds();
        if (dt > 0.1f) {
            dt = 0.1f;
        }

        sf::Event ev;
        while (window.pollEvent(ev)) {
            if (ev.type == sf::Event::Closed) {
                switchToConsoleRequested = false;
                window.close();
            } else if (ev.type == sf::Event::MouseButtonPressed) {
                handleMouseDown(sys, sf::Vector2i(ev.mouseButton.x, ev.mouseButton.y), ev.mouseButton.button);
            } else if (ev.type == sf::Event::MouseMoved) {
                handleMouseMove(sf::Vector2i(ev.mouseMove.x, ev.mouseMove.y));
            } else if (ev.type == sf::Event::MouseButtonReleased && ev.mouseButton.button == sf::Mouse::Left) {
                handleMouseUp();
            } else if (ev.type == sf::Event::MouseButtonReleased && ev.mouseButton.button == sf::Mouse::Right) {
                handleMouseUp();
            } else if (ev.type == sf::Event::MouseWheelScrolled) {
                bool shift = sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) ||
                             sf::Keyboard::isKeyPressed(sf::Keyboard::RShift);
                handleMouseWheel(sf::Vector2i(ev.mouseWheelScroll.x, ev.mouseWheelScroll.y),
                                 ev.mouseWheelScroll.delta, shift);
            } else if (ev.type == sf::Event::TextEntered && currentScreen == VS_DASHBOARD && modal.modalType != VM_NONE) {
                sf::Uint32 ch = ev.text.unicode;
                if (ch == 8) {
                    string& val = modal.values[modal.activeField];
                    if (!val.empty()) val.pop_back();
                } else if (ch == 13) {
                    submitModal(sys);
                } else if (ch == 9) {
                    if (modal.fieldCount > 0) {
                        modal.activeField = (modal.activeField + 1) % modal.fieldCount;
                    }
                } else if (ch >= 32 && ch < 127) {
                    modal.values[modal.activeField] += static_cast<char>(ch);
                }
            } else if (ev.type == sf::Event::KeyPressed) {
                if (ev.key.code == sf::Keyboard::Escape) {
                    if (currentScreen == VS_OPTIONS) {
                        playUiSound(0);
                        optionsNotice = "";
                        currentScreen = (returnScreen == VS_OPTIONS) ? VS_TITLE : returnScreen;
                    } else if (currentScreen == VS_DASHBOARD) {
                        if (modal.modalType != VM_NONE) {
                            modal.modalType = VM_NONE;
                            setStatus("Modal cancelled.", false);
                        } else if (avlOverlayOpen) {
                            avlOverlayOpen = false;
                        } else if (hamburgerOpen) {
                            hamburgerOpen = false;
                        }
                    }
                } else if (ev.key.code == sf::Keyboard::Space && currentScreen == VS_DASHBOARD &&
                           modal.modalType == VM_NONE && !avlOverlayOpen) {
                    if (tripAnimActive) {
                        finishTripExecutionNow(sys);
                    } else if (pathAnimActive && pathAnimRoute.pathLength > 1) {
                        pathAnimEdgeProgress = static_cast<float>(pathAnimRoute.pathLength - 1);
                    }
                } else if (ev.key.code == sf::Keyboard::Up && currentScreen == VS_DASHBOARD &&
                           modal.modalType != VM_NONE && modal.fieldCount > 0) {
                    modal.activeField = (modal.activeField - 1 + modal.fieldCount) % modal.fieldCount;
                } else if (ev.key.code == sf::Keyboard::Down && currentScreen == VS_DASHBOARD &&
                           modal.modalType != VM_NONE && modal.fieldCount > 0) {
                    modal.activeField = (modal.activeField + 1) % modal.fieldCount;
                }
            }
        }

        // Advance active delta-time animations, popups, and flash highlights
        elapsedClock += dt;
        float mult = getSpeedMultiplier();

        if (pathAnimActive && pathAnimRoute.pathLength > 1) {
            if (!animationsEnabled || speedMode == 2) {
                pathAnimEdgeProgress = static_cast<float>(pathAnimRoute.pathLength - 1);
            } else {
                pathAnimEdgeProgress += dt * 3.0f * mult;
                float maxE = static_cast<float>(pathAnimRoute.pathLength - 1);
                if (pathAnimEdgeProgress > maxE) {
                    pathAnimEdgeProgress = maxE;
                }
            }
        }

        if (tripAnimActive) {
            if (!animationsEnabled) {
                finishTripExecutionNow(sys);
            } else {
                advanceTripAnimation(sys, dt);
            }
        }

        if (chargeSlideActive) {
            if (!animationsEnabled) {
                chargeSlideActive = false;
                chargeSlideT = 0.0f;
            } else {
                chargeSlideT += dt * 2.2f * mult;
                if (chargeSlideT >= 1.0f) {
                    chargeSlideActive = false;
                    chargeSlideT = 0.0f;
                }
            }
        }

        FloatingPopup* pCurr = popupsHead;
        FloatingPopup* pPrev = nullptr;
        while (pCurr != nullptr) {
            pCurr->timer += dt;
            if (pCurr->timer >= pCurr->duration) {
                FloatingPopup* dead = pCurr;
                pCurr = pCurr->next;
                if (pPrev == nullptr) popupsHead = pCurr;
                else pPrev->next = pCurr;
                delete dead;
            } else {
                pPrev = pCurr;
                pCurr = pCurr->next;
            }
        }

        VisualFlash* fCurr = flashesHead;
        VisualFlash* fPrev = nullptr;
        while (fCurr != nullptr) {
            fCurr->timer += dt;
            if (fCurr->timer >= fCurr->duration) {
                VisualFlash* dead = fCurr;
                fCurr = fCurr->next;
                if (fPrev == nullptr) flashesHead = fCurr;
                else fPrev->next = fCurr;
                delete dead;
            } else {
                fPrev = fCurr;
                fCurr = fCurr->next;
            }
        }

        NodePopWave* wCurr = popWavesHead;
        NodePopWave* wPrev = nullptr;
        while (wCurr != nullptr) {
            wCurr->timer += dt;
            if (!animationsEnabled || wCurr->timer >= wCurr->duration) {
                NodePopWave* dead = wCurr;
                wCurr = wCurr->next;
                if (wPrev == nullptr) popWavesHead = wCurr;
                else wPrev->next = wCurr;
                delete dead;
            } else {
                wPrev = wCurr;
                wCurr = wCurr->next;
            }
        }

        renderFrame(sys);
    }

    return switchToConsoleRequested;
}

void Visualizer::showRouteWindow(WarehouseSystem& sys, const string& startId, const string& endId, bool isBfs) {
    selectedLoc1 = startId;
    selectedLoc2 = endId;
    initWindowAndFont();
    rebuildNodeLayout(sys.getGraph());
    fitCameraToWorld();

    if (isBfs) {
        RouteResult route = sys.getGraph().findUnweightedPathBFS(startId, endId);
        if (route.reachable) {
            int hops = (route.pathLength > 0) ? (route.pathLength - 1) : 0;
            startPathAnimation(route, true);
            setStatus("BFS (" + to_string(hops) + " hops, Dist " + to_string(route.totalDistance) +
                      "): " + formatRouteSequence(route));
        } else {
            pathAnimActive = false;
            setStatus("BFS: " + startId + " and " + endId + " are NOT connected.", true);
        }
    } else {
        RouteResult route = sys.getGraph().findShortestRouteDijkstra(startId, endId);
        startPathAnimation(route, false);
        if (route.reachable) {
            setStatus("Dijkstra (Dist " + to_string(route.totalDistance) + "): " + formatRouteSequence(route));
        } else {
            setStatus("Dijkstra: No open path between " + startId + " and " + endId + ".", true);
        }
    }
    runInteractive(sys, false);
}

void Visualizer::showTripWindow(WarehouseSystem& sys, Order* order) {
    if (order != nullptr) {
        selectedOrderId = order->orderId;
    }
    initWindowAndFont();
    rebuildNodeLayout(sys.getGraph());
    fitCameraToWorld();
    startTripAnimation(sys, order);
    runInteractive(sys, false);
}

void Visualizer::showChargingWindow(WarehouseSystem& sys, const string& completedRobotId,
                                    const string& promotedRobotId, const string& stationId, int slotIndex) {
    initWindowAndFont();
    rebuildNodeLayout(sys.getGraph());
    fitCameraToWorld();

    const ChargingStation* st = sys.getChargingManager().findStation(stationId);
    if (st != nullptr) {
        float sx = 0.0f, sy = 0.0f;
        if (findNodeScreenPos(st->locationId, sx, sy)) {
            if (!completedRobotId.empty()) {
                addFloatingPopup("100% Charged!", sx, sy - 24.0f, COL_PACK_GREEN, 1.8f);
                addFlashLocation(st->locationId, COL_PACK_GREEN, completedRobotId + " CHARGED");
            }
            if (!promotedRobotId.empty() && slotIndex >= 0) {
                float qStartX = sx + 48.0f + static_cast<float>(st->totalSlots) * 56.0f + 16.0f;
                chargeSlideActive = true;
                chargeSlideT = 0.0f;
                chargeSlideRobotId = promotedRobotId;
                chargeSlideStart = sf::Vector2f(qStartX + 23.0f, sy);
                chargeSlideEnd = sf::Vector2f(sx + 48.0f + static_cast<float>(slotIndex) * 56.0f + 25.0f, sy);
            }
        }
    }
    setStatus("Charging update at " + stationId + ": " + completedRobotId + " finished.", false);
    runInteractive(sys, false);
}

void Visualizer::showUndoWindow(WarehouseSystem& sys, const string& kind,
                                const string& id1, const string& id2) {
    initWindowAndFont();
    rebuildNodeLayout(sys.getGraph());
    fitCameraToWorld();

    if (!id1.empty() && !id2.empty() &&
        sys.getGraph().locationExists(id1) && sys.getGraph().locationExists(id2)) {
        addFlashEdge(id1, id2, COL_PACK_GREEN, "UNDONE");
    } else if (!id1.empty()) {
        string rLoc = sys.getGraph().getRackLocation(id1);
        if (!rLoc.empty()) {
            addFlashLocation(rLoc, COL_PACK_GREEN, "UNDONE");
        } else {
            Robot* r = sys.getFleet().findRobot(id1);
            if (r != nullptr) {
                addFlashLocation(r->getCurrentLocation(), COL_PACK_GREEN, id1 + " UNDONE");
            }
        }
    }
    setStatus("Undo applied (" + kind + "): " + id1 + (id2.empty() ? "" : " <-> " + id2), false);
    runInteractive(sys, false);
}
