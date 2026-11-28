// Settings > Cars > Import cars from a .zip: the cars in one or more zips
// installed into the cars folder (app/custom_cars.h), each checked as the
// renderer reads it before it takes its place.
//
// A car in a zip is a folder holding bodies.m2car, at any depth
// (cars/NAME/..., NAME/..., a/b/NAME/...), or those files at the zip's root
// (one car, named after the zip). Only the car's own files are taken
// (bodies.m2car, liveries.rgba, wheel.m2car, car.ini, preview.png,
// CREDITS.txt, CREDITOS.txt); every other member is counted and left out.
// A zip with an unsafe path (absolute, "..", a drive letter, a backslash) is
// refused whole. The folder's name is made of lower-case letters, digits,
// '-' and '_' only.
//
// An installed car is never replaced without the player's word: a car whose
// folder already exists is reported in `existing`, untouched, and
// replace_cars() installs it only when called for it. Each car is unpacked
// into a hidden folder in the cars folder (a dot-name: list_cars skips it),
// checked with car_problem(), and only then moved into place; a replacement
// that fails leaves the installed car as it was.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace app {

constexpr uint64_t kCarImportMaxFile = 64ull << 20;  // one member, unpacked
constexpr uint64_t kCarImportMaxCar = 256ull << 20;  // one car's files, unpacked
constexpr uint64_t kCarImportMaxZip = 512ull << 20;  // the zip file (read whole into memory)

// A car of a zip whose folder is already installed: what replace_cars() needs.
struct ExistingCar {
    std::string zip;        // the zip file (UTF-8)
    std::string member_dir; // the car's folder inside the zip ("" at its root)
    std::string folder;     // the cars folder's name it would take
};

struct CarImportProblem {
    std::string what; // a folder's name, or a zip's file name
    std::string why;  // English (the log's); the interface shows TX(why)
};

struct CarImportResult {
    std::vector<std::string> imported;       // new folders, installed
    std::vector<std::string> replaced;       // folders replaced on the player's word
    std::vector<ExistingCar> existing;       // already installed: left untouched, to be asked about
    std::vector<CarImportProblem> left_out;  // cars not installed, with the reason
    std::vector<CarImportProblem> refused;   // zips not read at all, or holding no car
    int ignored_files = 0;                   // members that are not a car's file
    void add(const CarImportResult &other);
};

// The cars of every zip into `cars_dir` (with its trailing separator; it must
// exist). A car whose folder exists goes to `existing`, untouched.
CarImportResult import_car_zips(const std::vector<std::string> &zips, const std::string &cars_dir);

// The cars the player chose to import again: each replaces its installed
// folder once the new one passes the checks.
CarImportResult replace_cars(const std::vector<ExistingCar> &chosen, const std::string &cars_dir);

// The cars folder, made where cars_dir_to_create() says when none exists yet;
// "" when it cannot be made (`error` says why).
std::string ensure_cars_dir(std::string &error);

} // namespace app
