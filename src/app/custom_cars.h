// Custom cars: the project's cars/ folder (beside roms/), one folder per car in
// the format of docs/CUSTOM-CARS.md. Settings > Cars lists the folders that
// load, after the game's own car; cars come in by hand or through the tab's
// import of a .zip (app/car_import.h).
#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace app {

struct CustomCar {
    std::string folder; // the folder's name, what launcher.ini's player_car= keeps
    std::string name;   // car.ini's name=, else the folder's name
    std::string credit; // the credits file's first line, its links left out
    std::string id;     // car_identity(): the same id, the same car on another player's machine
};

struct CustomCarList {
    std::vector<CustomCar> cars;       // the cars that load, sorted by name
    std::vector<std::string> skipped;  // "FOLDER: why", one per folder left out
};

// The cars folder with a trailing separator: cars/ beside the .AppImage when
// run as one, else the project's cars/ (beside the build folder, as roms/),
// else cars/ in the working folder; "" when none exists. M2_CARS_DIR
// (diagnostic: tests, captures) names the one folder to use instead.
std::string cars_dir();

// Where the first import makes the cars folder when cars_dir() finds none:
// the first place cars_dir() looks for this kind of run (beside the
// .AppImage, else the project's cars/ beside the build folder).
std::string cars_dir_to_create();

// The folder holding the running .AppImage file, with a trailing separator
// ("" when not run as an AppImage): the game's own folders (roms/, cars/,
// textures/) sit beside it, the image itself being read-only.
inline std::string beside_appimage() {
    const char *image = std::getenv("APPIMAGE"); // set by the AppImage runtime: the .AppImage file
    if (!image || !*image) return {};
    const auto dir = std::filesystem::u8path(image).parent_path().u8string();
    return std::string(dir.begin(), dir.end()) + "/";
}

// Every folder of `dir` checked against the format: bodies.m2car and
// liveries.rgba as the renderer reads them (wheel.m2car, car.ini, preview.png
// and the credits optional). The checks are kept per folder until one of its
// files changes.
CustomCarList list_cars(const std::string &dir);

// Why the folder is not a car ("" when it loads), in English for the log.
std::string car_problem(const std::string &folder_path);

// A car's identity across machines (online: which car another player drives):
// 16 hex digits, FNV-1a 64 over its shape and paint (bodies.m2car,
// liveries.rgba, wheel.m2car), each file's name and size before its bytes, a
// missing one counted as such. Two copies of a folder give the same id
// wherever they are; a change to any of those files gives another. car.ini
// is left out: its name and glass may differ (or its line endings, edited on
// Windows) and the car is still the same. "" when bodies.m2car cannot be read.
std::string car_identity(const std::string &folder_path);

// Another player's car (its folder's name and id) among this machine's cars.
enum class CarMatch {
    Same,      // a car of that folder with that id: drawn as theirs
    Missing,   // no car of that folder here
    Different, // that folder here, another version of it (another id)
};
CarMatch match_car(const CustomCarList &list, const std::string &folder, const std::string &id,
                   const CustomCar **found = nullptr);

} // namespace app
