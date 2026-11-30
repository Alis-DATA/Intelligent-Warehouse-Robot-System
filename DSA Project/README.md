# Intelligent Warehouse Robot and Automated Order Fulfillment System

**Course:** CL2001 – Data Structures (BCS 3 – Fall 2026)
**Section:** CS-3A  


## Team Members

| Name | Roll Number | Responsibilities |
| :--- | :--- | :--- |
| `[Ali Haider Mubarik]` | `24F-0788` | `[Graph, Pathfinding & Core Integration / Console UI]` |
| `[Talha Rizwan]` | `25F-0830` | `[AVL Product Inventory, Customer Orders & Queue]` |
| `[Hassan Khalid Chaudry]` | `25F-0669` | `[Robot Fleet, Picking Planner]` |
| `[Aman Sadiq]` | `25F-0681` | `[Charging, Undo & SFML Visualizer]` |

---

## Project Overview

This C++ semester project simulates an automated warehouse order-fulfillment pipeline across **8 integrated modules** built in Visual Studio (`x64`). All locations, pathways, racks, products, inventory levels, charging stations, robots, and customer orders are loaded from external `.txt` files on startup, and core storage/traversal mechanics are built from scratch without STL containers.

The program provides two interfaces over the same underlying warehouse state:

1. **2D Interactive SFML 2.6.2 Visualizer (Default Startup)**
   - **`VS_TITLE` (Frameless Starter Screen):** Displays live counts loaded from `data/*.txt` (`Locations | Racks | Robots | Pending Orders`) alongside **Start Program**, **Options**, and **Exit** buttons with hover state inversion.
   - **`VS_OPTIONS` (Preferences Screen):** Lets the user toggle visual animations (**ON / OFF**) and synthesized Windows PCM audio cues via `winmm.lib` (**ON / OFF** + **Test Sound** preview).
   - **`VS_DASHBOARD` (Main Workspace):** Combines a zoomable/pannable warehouse map canvas (with curved quadratic Bezier edges that route cleanly around intermediate nodes, white `RK##` rack badges, clickable nodes with pop-wave rings and neighbor summaries, and charging slot/FIFO queue views), top-bar controls (`BFS`, `Dijkstra`, `Plan Order`, `Exec Trip`, `Speed: 1x/2x/Skip` or `Anim: OFF`, `Charge`, `Finish Chg`, `Undo`), bottom pathway/plan quick buttons (`Block`, `Reopen`, `Del Edge`, `Recalc`, `Cancel`), a right-hand **Operations Inspector** (`Pending Orders`, `Active Picking Plan`, `Robot Fleet` with `Avg Fleet Battery` bar, and `Undo History`), a `≡` system drawer with interactive modals, and a graphical **AVL Tree Overlay** flagging items below reorder level.

2. **Console Menu Mode (Backup / Direct CLI)**
   - Accessible directly with the `--console` command-line argument or anytime inside the GUI by selecting **Switch to Console Mode** from the top-left `≡` system menu (`WarehouseSystem::run()`).
   - Covers every operation from Modules 1–8 sequentially through validated menus, including quick-insertion helpers and on-demand SFML animation previews (`showRouteWindow`, `showTripWindow`, `showChargingWindow`, `showUndoWindow`).

---

## Course Constraints & Engineering Rules

- **Zero STL Containers:** Core logic and UI state strictly avoid `<vector>`, `<list>`, `<map>`, `<set>`, `<queue>`, `<stack>`, `<priority_queue>`, `<deque>`, `<unordered_map>`, `<unordered_set>`, and smart pointers. Only permitted standard utilities (`<string>`, `<iostream>`, `<fstream>`, `<sstream>`, `<iomanip>`, `<cmath>`, `<climits>`) are used.
- **Manual Memory Management:** Every dynamically allocated node, adjacency list edge, route array, trip stop, and PCM sound buffer is allocated and freed manually with `new`/`delete` and `new[]`/`delete[]`. Pointer-owning classes implement explicit destructors and disable accidental shallow copies (`= delete`, with `RouteResult` implementing a deep-copy constructor and assignment operator).
- **CRT Debug Leak Checking:** `main.cpp` enables `_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF)` under `_MSC_VER` so Visual Studio Debug runs verify clean teardown with zero heap leaks on exit.
- **Zero Hardcoded Entities:** All initial warehouse graph topology, products, rack stock, robots, chargers, and orders come exclusively from `data/*.txt`.

---

## Manual Data Structures & Algorithms (Modules 1–8)

| Module | Custom Classes & Structs | Manual Data Structure / Algorithm | Key Rules & Behavior |
| :--- | :--- | :--- | :--- |
| **1. Layout & Pathways** | `WarehouseGraph`, `LocationNode`, `PathwayEdge`, `RackMappingNode`, `RouteResult` | Singly-linked vertex list + manual undirected adjacency lists; linked-list BFS (`BFSQueueNode`) & Dijkstra (`new[]` distance/parent arrays) | Both BFS and Dijkstra skip `BLOCKED` edges. Dijkstra ties break by smaller total distance -> fewer hops -> lexicographical path order. |
| **2. Product Inventory** | `ProductAVLTree`, `ProductNode`, `RackEntry`, `ReservationRecord`, `RackAllocationNode` | Height-balanced AVL Tree (LL/RR/LR/RL rotations) with nested linked lists for rack stock and per-order reservations | Blocks product deletion if reserved, prevents quantity updates below reserved counts, and allocates racks greedily by Dijkstra distance -> higher available qty -> smaller `RackID`. Flags `available < reorderLevel`. |
| **3. Customer Orders** | `OrderManager`, `Order`, `OrderItem`, `PendingOrderQueue`, `OrderQueueNode` | Singly-linked master order list, per-order linked item list, and manual FIFO linked-list queue (`frontPtr`/`rearPtr`) | Orders enqueue in FCFS arrival order; duplicate items in an order merge quantities; `O(n)` queue removal on cancellation releases reservations and frees assigned robots (`Partially Fulfilled` / `Completed` orders cannot be cancelled). |
| **4. Robot Fleet** | `RobotFleet`, `RobotListNode`, `Robot`, `Picker`, `Carrier`, `HeavyDuty` | Singly-linked list storing polymorphic `Robot*` subclasses | Enforces capacity limits and order eligibility (`Picker <= 15 kg`, item `<= 5 kg`, rate `0.20`; `Carrier 15–30 kg`, rate `0.25`; `Heavy-duty <= 60 kg` for orders `> 15 kg` or items `> 10 kg`, rate `0.35`). Battery formula: `distance * rate * (1 + 0.5 * carriedWeight / maxCapacity)`. |
| **5. Picking Planner** | `PickingPlanner`, `PickingPlan`, `Trip`, `TripStop` | Linked list of multi-trip legs (`Trip` -> `TripStop`) + Dijkstra nearest-reachable-rack greedy heuristic | Splits loads exceeding robot capacity at whole-unit boundaries via the nearest packing station. Selects robots by fewest trips -> smallest distance -> smallest `RobotID`, enforcing a `+10%` battery safety reserve. Reserves all-or-nothing. |
| **6. Trip Execution** | `PickingPlanner` execution/rerouting methods | Step-by-step pre-validation over `TripStop` linked lists | Validates all routes `OPEN`, battery + reserve, capacity, and stock before mutating state. `collected` flags prevent double deduction. Supports `recalculateRoutes()` and `cancelAssignment()` (re-queuing uncompleted orders to queue front). |
| **7. Battery & Charging** | `ChargingManager`, `ChargingStation`, `ChargingWaitQueue`, `ChargingQueueNode` | Linked list of stations, bounded slot arrays (`slots[10]`), and per-station FIFO linked-list wait queues | Sends low-battery robots (`< 20%`) to the nearest reachable station with a free slot (ties -> smaller `StationID`), or queues FIFO if busy. Finishing charge resets battery to `100.0%` and promotes the next queued robot. |
| **8. Undo History** | `UndoStack`, `UndoRecord` | Manual LIFO linked-list stack (`topNode`) | Tracks reversible quantity edits, pathway blocks, and maintenance toggles. Rejects unsafe undos (e.g., restored qty `< reserved`, robot busy/charging) without popping until resolved or discarded. |

---

## Repository Structure

```text
WarehouseFulfillmentSystem/
├── README.md
├── WarehouseFulfillmentSystem.vcxproj
├── WarehouseFulfillmentSystem.vcxproj.filters
├── ChargingManager.cpp
├── ChargingManager.h
├── ConsoleUI.cpp
├── ConsoleUI.h
├── OrderManager.cpp
├── OrderManager.h
├── PickingPlanner.cpp
├── PickingPlanner.h
├── ProductInventory.cpp
├── ProductInventory.h
├── RobotFleet.cpp
├── RobotFleet.h
├── UndoStack.cpp
├── UndoStack.h
├── Utils.cpp
├── Utils.h
├── Visualizer.cpp
├── Visualizer.h
├── WarehouseGraph.cpp
├── WarehouseGraph.h
├── WarehouseSystem.cpp
├── WarehouseSystem.h
├── main.cpp
└── data/
    ├── chargers.txt
    ├── inventory.txt
    ├── locations.txt
    ├── orders.txt
    ├── pathways.txt
    ├── products.txt
    ├── racks.txt
    └── robots.txt
```

---

## Build & Run Instructions (Visual Studio x64)

### Prerequisites
- **Microsoft Visual Studio** (2022 / C++ Desktop Development toolset) targeting the **x64** platform (`Debug` or `Release`).
- **SFML 2.6.2 (64-bit Visual C++)** placed under the solution's external directory matching `.vcxproj`:
  - Include path: `$(SolutionDir)external\SFML-2.6.2\include`
  - Library path: `$(SolutionDir)external\SFML-2.6.2\lib`
  - Linked SFML modules: `sfml-graphics`, `sfml-window`, `sfml-system` (`-d` suffix in Debug) and their runtime DLLs copied beside the built executable.
  - **Audio note:** Sound feedback uses Windows `winmm.lib` (`PlaySoundA`) with runtime PCM buffer synthesis in `Visualizer.cpp`, so `sfml-audio` and external audio files are **not** required.

### Building & Launching
1. Open the Visual Studio project (`WarehouseFulfillmentSystem.vcxproj`) inside its solution.
2. Select **`Debug`** or **`Release`** and platform **`x64`**, then run **Build -> Rebuild Solution** (`Ctrl+Shift+B`).
3. Ensure the working directory contains `data/` (`Utils::resolveDataFilePath` checks both `data/...` and `../data/...`).
4. Run the program:
   - **Standard Launch (Default SFML GUI):** Runs without arguments (`WarehouseFulfillmentSystem.exe`) to load all 8 `.txt` files and open the `VS_TITLE` starter screen.
   - **Console Menu Mode:** Launch with `--console` (`WarehouseFulfillmentSystem.exe --console`), or click **Start Program**, open the top-left `≡` drawer, and click **Switch to Console Mode**.

---

## Built-In Test Scenarios (`data/*.txt`)

The included dataset loads **16 locations** (`2` packing stations `L01`/`L12`, `2` charging bays `L15`/`L16`, `12` racks `RK01`–`RK12`), **25 pathways**, **12 products** (`P101`–`P112`) across **23 inventory entries**, **2 charging stations**, **6 robots**, and **10 customer orders** (`O101`–`O110`) covering all key rubric edge cases:

- **Pre-Blocked Pathway (`L04 <-> L06`, distance 3, `BLOCKED`):** Forces pathfinding around `L04–L06` at startup and demonstrates runtime blocking, reopening, and undo restoration.
- **Unweighted BFS vs. Weighted Dijkstra (`L03 -> L12`):** Clicking `L03` then `L12` illustrates how unweighted BFS (`L03 -> L01 -> L15 -> L12`, 3 hops, distance **16**) differs from Dijkstra shortest weighted path (`L03 -> L05 -> L08 -> L12`, 3 hops, distance **13**).
- **Low-Stock Alert & Shortage Handling (`P112` & `O105`):** `P112` has `4` units stocked in `RK11` against a reorder threshold of `10` (`4 < 10`, highlighted in red inside the AVL Tree overlay). Order `O105` requests `12` units of `P112`, triggering the partial-reserve / skip shortage flow.
- **Heavy Multi-Trip Splitting (`O106`):** `O106` (`P108:3, P111:3`) totals `3 x 12.0 + 3 x 14.0 = 78.0 kg`, exceeding the maximum single-robot capacity (`RB04`, `50.0 kg`), requiring multi-trip planning through a packing station.
- **Multi-Rack Allocation (`O107`):** Requesting `18` units of `P101` cannot be satisfied by any single rack (`RK01:12`, `RK03:10`, `RK05:8`), exercising Module 2's deterministic nearest-rack split.
- **Low-Battery Robot & FIFO Charging Queues (`RB05`, `C01`, `C02`):** `RB05` (`Picker`, `L05`) starts at `15.0%` battery (`< 20.0%`), ready to charge at `C01` (`L15`, `1` slot) or `C02` (`L16`, `2` slots) and fill/promote per-station `ChargingWaitQueue` entries.
