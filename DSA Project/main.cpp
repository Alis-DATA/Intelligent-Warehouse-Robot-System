#include "WarehouseSystem.h"
#include "Visualizer.h"
#include <string>

#ifdef _MSC_VER
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#endif

using namespace std;

// Program entry point: loads external .txt files and opens the SFML Visualizer immediately.
// Pass --console to launch directly in text menu mode instead.
int main(int argc, char* argv[]) {
#ifdef _MSC_VER
    // Automatically report any heap memory leaks in Visual Studio Debug builds
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    if (argc > 1 && string(argv[1]) == "--console") {
        WarehouseSystem consoleApp;
        consoleApp.run(false);
        return 0;
    }

    WarehouseSystem sys;
    sys.loadAllData();
    Visualizer vis;
    if (vis.runInteractive(sys)) {
        sys.run(true);
    }

    return 0;
}
