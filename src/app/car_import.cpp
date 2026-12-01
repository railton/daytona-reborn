#include "app/car_import.h"

#include "app/custom_cars.h"
#include "app/i18n_mark.h"
#include "runtime/zip.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>

namespace app {

namespace fs = std::filesystem;

void CarImportResult::add(const CarImportResult &o) {
    imported.insert(imported.end(), o.imported.begin(), o.imported.end());
    replaced.insert(replaced.end(), o.replaced.begin(), o.replaced.end());
    existing.insert(existing.end(), o.existing.begin(), o.existing.end());
    left_out.insert(left_out.end(), o.left_out.begin(), o.left_out.end());
    refused.insert(refused.end(), o.refused.begin(), o.refused.end());
    ignored_files += o.ignored_files;
}

namespace {

// a car's files, as written into its folder (lod.m2car: its reduced bodies, for the other players online)
const char *const kCarFiles[] = {"bodies.m2car", "liveries.rgba", "wheel.m2car", "car.ini",
                                 "preview.png",  "CREDITS.txt",   "CREDITOS.txt", "lod.m2car"};

std::string lower(std::string s) {
    for (char &c : s) c = char(std::tolower((unsigned char)c));
    return s;
}

std::string utf8(const fs::path &p) {
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

// a member's path that stays inside the folder it is unpacked into
bool safe_member(const std::string &name) {
    if (name.empty() || name[0] == '/') return false;
    if (name.find_first_of(std::string("\\:\0", 3)) != std::string::npos) return false; // backslash, drive letter, NUL
    size_t at = 0;
    while (at <= name.size()) {
        const size_t end = std::min(name.find('/', at), name.size());
        const std::string part = name.substr(at, end - at);
        if (part.empty() || part == "." || part == "..") return false;
        at = end + 1;
    }
    return true;
}

// the folder's name: lower-case letters, digits, '-' and '_'; anything else one '_'
std::string folder_name(const std::string &raw) {
    std::string out;
    for (unsigned char c : raw) {
        const bool keep = std::isalnum(c) && c < 0x80;
        const char put = keep ? char(std::tolower(c)) : (c == '-' ? '-' : '_');
        if (put == '_' && !out.empty() && out.back() == '_') continue;
        out += put;
    }
    while (!out.empty() && (out.front() == '_' || out.front() == '-')) out.erase(out.begin());
    while (!out.empty() && (out.back() == '_' || out.back() == '-')) out.pop_back();
    if (out.size() > 64) out.resize(64);
    if (out.empty()) out = "car";
    // names Windows keeps for devices
    static const std::set<std::string> reserved = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5",
                                                   "com6", "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4",
                                                   "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    if (reserved.count(out)) out += "-car";
    return out;
}

struct Candidate {
    std::string dir;                          // inside the zip, "" at its root
    std::string folder;                       // the cars folder's name
    std::map<std::string, std::string> files; // the file's name -> the member
    uint64_t bytes = 0, largest = 0;
};

struct Scan {
    std::vector<Candidate> cars;
    int ignored = 0;
};

// the cars of a zip; throws rt::ZipError with an English reason (TXN) for a zip refused whole
Scan scan(const rt::Zip &zip, const std::string &zip_path) {
    Scan s;
    std::map<std::string, size_t> by_dir; // a car's folder in the zip -> its index
    for (const auto &[name, e] : zip.entries()) {
        if (name.rfind("__MACOSX/", 0) == 0) continue; // macOS's resource forks: not files of the car
        if (!safe_member(name)) {
            std::fprintf(stderr, "daytona: car import: %s: unsafe path in the zip: %s\n", zip_path.c_str(), name.c_str());
            throw rt::ZipError(TXN("it holds an unsafe path (absolute, '..', a drive or a backslash): nothing taken"));
        }
        const size_t slash = name.find_last_of('/');
        const std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
        if (lower(base) == "bodies.m2car") by_dir.emplace(slash == std::string::npos ? "" : name.substr(0, slash), 0);
    }
    for (auto &[dir, index] : by_dir) {
        index = s.cars.size();
        Candidate c;
        c.dir = dir;
        const std::string raw = dir.empty() ? utf8(fs::u8path(zip_path).stem()) : dir.substr(dir.find_last_of('/') + 1);
        c.folder = folder_name(raw);
        s.cars.push_back(std::move(c));
    }
    for (const auto &[name, e] : zip.entries()) {
        if (name.rfind("__MACOSX/", 0) == 0) continue;
        const size_t slash = name.find_last_of('/');
        const std::string dir = slash == std::string::npos ? "" : name.substr(0, slash);
        const std::string base = lower(slash == std::string::npos ? name : name.substr(slash + 1));
        const auto car = by_dir.find(dir);
        const char *file = nullptr;
        for (const char *known : kCarFiles)
            if (base == lower(known)) file = known;
        if (car == by_dir.end() || !file || s.cars[car->second].files.count(file)) {
            ++s.ignored;
            continue;
        }
        Candidate &c = s.cars[car->second];
        c.files[file] = name;
        c.bytes += e.usize;
        c.largest = std::max<uint64_t>(c.largest, e.usize);
    }
    return s;
}

// a hidden folder in the cars folder that does not exist yet
fs::path hidden_folder(const fs::path &root, const char *tag, const std::string &folder) {
    static unsigned counter = 0;
    for (;;) {
        fs::path p = root / fs::u8path("." + std::string(tag) + "-" + folder + "-" + std::to_string(++counter));
        std::error_code ec;
        if (!fs::exists(p, ec)) return p;
    }
}

// removes its folder when it goes, whatever path the install took
struct Cleanup {
    fs::path path;
    ~Cleanup() {
        std::error_code ec;
        if (!path.empty()) fs::remove_all(path, ec);
    }
};

void leave_out(CarImportResult &r, const std::string &folder, const std::string &why) {
    std::fprintf(stderr, "daytona: car import: %s left out: %s\n", folder.c_str(), why.c_str());
    r.left_out.push_back({folder, why});
}

// one car of the zip unpacked, checked and moved into place
void install(const rt::Zip &zip, const Candidate &c, const fs::path &root, bool replace, CarImportResult &r) {
    if (!c.files.count("bodies.m2car")) return leave_out(r, c.folder, TXN("no bodies.m2car"));
    if (!c.files.count("liveries.rgba")) return leave_out(r, c.folder, TXN("no liveries.rgba"));
    if (c.largest > kCarImportMaxFile) return leave_out(r, c.folder, TXN("a file of it is larger than 64 MB"));
    if (c.bytes > kCarImportMaxCar) return leave_out(r, c.folder, TXN("its files are larger than 256 MB together"));
    const fs::path target = root / fs::u8path(c.folder);
    std::error_code ec;
    const bool exists = fs::exists(fs::symlink_status(target, ec));
    if (exists && !replace) {
        r.existing.push_back({{}, c.dir, c.folder});
        return;
    }
    Cleanup temp{hidden_folder(root, "import", c.folder)};
    if (!fs::create_directory(temp.path, ec)) return leave_out(r, c.folder, TXN("the cars folder cannot be written to"));
    for (const auto &[file, member] : c.files) {
        std::vector<uint8_t> data;
        try {
            data = zip.read(member);
        } catch (const rt::ZipError &e) {
            std::fprintf(stderr, "daytona: car import: %s: %s\n", c.folder.c_str(), e.what());
            return leave_out(r, c.folder, TXN("a file of it cannot be read from the zip (damaged, encrypted or an unknown compression)"));
        }
        std::ofstream out(temp.path / fs::u8path(file), std::ios::binary);
        out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
        out.close();
        if (!out) return leave_out(r, c.folder, TXN("the cars folder cannot be written to"));
    }
    if (const std::string problem = car_problem(utf8(temp.path)); !problem.empty()) return leave_out(r, c.folder, problem);
    if (!exists) {
        fs::rename(temp.path, target, ec);
        if (ec) return leave_out(r, c.folder, TXN("it cannot be moved into the cars folder"));
        r.imported.push_back(c.folder);
        std::fprintf(stderr, "daytona: car import: %s installed\n", c.folder.c_str());
        return;
    }
    // the installed car set aside, the new one put in its place, the old one
    // removed only then; put back if the new one cannot take its place
    Cleanup old{hidden_folder(root, "replaced", c.folder)};
    fs::rename(target, old.path, ec);
    if (ec) {
        old.path.clear();
        return leave_out(r, c.folder, TXN("the installed car cannot be moved aside (in use?): it is kept"));
    }
    fs::rename(temp.path, target, ec);
    if (ec) {
        std::error_code back;
        fs::rename(old.path, target, back);
        if (back) // never removed: the installed car stays in its hidden folder for the player to put back
            std::fprintf(stderr, "daytona: car import: %s could not be put back; it is in %s\n", c.folder.c_str(),
                         utf8(old.path).c_str());
        old.path.clear();
        return leave_out(r, c.folder, TXN("it cannot be moved into the cars folder: the installed car is kept"));
    }
    r.replaced.push_back(c.folder);
    std::fprintf(stderr, "daytona: car import: %s replaced\n", c.folder.c_str());
}

std::string file_name(const std::string &zip) { return utf8(fs::u8path(zip).filename()); }

// the zip read whole, or the reason it is refused
bool open_zip(const std::string &path, std::unique_ptr<rt::Zip> &zip, CarImportResult &r) {
    const std::string name = file_name(path);
    auto refuse = [&](const std::string &why) {
        std::fprintf(stderr, "daytona: car import: %s refused: %s\n", path.c_str(), why.c_str());
        r.refused.push_back({name, why});
        return false;
    };
    std::error_code ec;
    const auto size = fs::file_size(fs::u8path(path), ec);
    if (ec) return refuse(TXN("it cannot be opened"));
    if (size > kCarImportMaxZip) return refuse(TXN("it is larger than 512 MB"));
    try {
        zip = std::make_unique<rt::Zip>(path, rt::ZipNames::full);
    } catch (const rt::ZipError &e) {
        const std::string what = e.what();
        std::fprintf(stderr, "daytona: car import: %s\n", what.c_str());
        if (what.find("zip64") != std::string::npos) return refuse(TXN("it is a zip64 archive (over 4 GB or 65535 files), which is not read"));
        return refuse(TXN("it is not a zip file, or it is damaged"));
    }
    return true;
}

} // namespace

CarImportResult import_car_zips(const std::vector<std::string> &zips, const std::string &cars_dir) {
    CarImportResult r;
    const fs::path root = fs::u8path(cars_dir);
    std::set<std::string> taken; // the folders this import fills: a second car of the same name is left out
    for (const std::string &path : zips) {
        std::unique_ptr<rt::Zip> zip;
        if (!open_zip(path, zip, r)) continue;
        Scan s;
        try {
            s = scan(*zip, path);
        } catch (const rt::ZipError &e) {
            r.refused.push_back({file_name(path), e.what()});
            continue;
        }
        r.ignored_files += s.ignored;
        if (s.cars.empty()) {
            std::fprintf(stderr, "daytona: car import: %s holds no car (no bodies.m2car)\n", path.c_str());
            r.refused.push_back({file_name(path), TXN("no car in it (no folder holding bodies.m2car)")});
            continue;
        }
        for (const Candidate &c : s.cars) {
            if (!taken.insert(c.folder).second) {
                leave_out(r, c.folder, TXN("another car of this import has the same folder name"));
                continue;
            }
            const size_t before = r.existing.size();
            install(*zip, c, root, false, r);
            if (r.existing.size() > before) r.existing.back().zip = path;
        }
    }
    return r;
}

CarImportResult replace_cars(const std::vector<ExistingCar> &chosen, const std::string &cars_dir) {
    CarImportResult r;
    const fs::path root = fs::u8path(cars_dir);
    std::map<std::string, std::vector<const ExistingCar *>> by_zip;
    for (const ExistingCar &c : chosen) by_zip[c.zip].push_back(&c);
    for (const auto &[path, cars] : by_zip) {
        std::unique_ptr<rt::Zip> zip;
        if (!open_zip(path, zip, r)) continue;
        Scan s;
        try {
            s = scan(*zip, path);
        } catch (const rt::ZipError &e) {
            r.refused.push_back({file_name(path), e.what()});
            continue;
        }
        for (const ExistingCar *want : cars) {
            const auto it = std::find_if(s.cars.begin(), s.cars.end(), [&](const Candidate &c) {
                return c.dir == want->member_dir && c.folder == want->folder;
            });
            if (it == s.cars.end()) leave_out(r, want->folder, TXN("it is no longer in the zip"));
            else install(*zip, *it, root, true, r);
        }
    }
    return r;
}

std::string ensure_cars_dir(std::string &error) {
    if (std::string dir = cars_dir(); !dir.empty()) return dir;
    const std::string dir = cars_dir_to_create();
    std::error_code ec;
    fs::create_directories(fs::u8path(dir), ec);
    if (ec || cars_dir().empty()) {
        error = ec ? ec.message() : std::string("not found after it was made");
        std::fprintf(stderr, "daytona: car import: cannot make the cars folder %s: %s\n", dir.c_str(), error.c_str());
        return {};
    }
    std::fprintf(stderr, "daytona: car import: made the cars folder %s\n", dir.c_str());
    return cars_dir();
}

} // namespace app
