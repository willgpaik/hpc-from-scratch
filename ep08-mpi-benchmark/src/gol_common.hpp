#ifndef GOL_COMMON_HPP
#define GOL_COMMON_HPP

// Shared helpers for the Game of Life demos.
// The three programs (serial, OpenMP, MPI+OpenMP) all include this file so that
// the only real difference between them is how the work is divided up.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

typedef unsigned char Cell;

struct GolConfig {
    int nx = 10000;              // global rows
    int ny = 10000;              // global columns
    int steps = 100;             // generations to simulate
    std::string pattern = "glider";
    std::string place = "center";  // center | origin | R,C
    std::string out;             // frame dump path, empty means benchmark mode
    int every = 1;               // dump every Nth generation
    double density = 0.15;       // for pattern=random
    std::uint64_t seed = 12345;  // for pattern=random
    bool no_halo = false;        // MPI only: skip the halo exchange on purpose
};

// ---------------------------------------------------------------------------
// Row decomposition. Used by the MPI version, and by the frame writer so that
// every version agrees on which global row is which.
// ---------------------------------------------------------------------------
inline void row_range(int nx, int nranks, int rank, int &start, int &count) {
    int base = nx / nranks;
    int rem = nx % nranks;
    count = base + (rank < rem ? 1 : 0);
    start = rank * base + (rank < rem ? rank : rem);
}

// ---------------------------------------------------------------------------
// Deterministic hash based random fill. Using a hash of the global cell index
// instead of a sequential RNG means the same grid comes out no matter how many
// ranks the work is split across.
// ---------------------------------------------------------------------------
inline std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

inline bool random_cell(std::uint64_t seed, int nx, int ny, int r, int c, double density) {
    (void)nx;
    std::uint64_t h = splitmix64(seed ^ (static_cast<std::uint64_t>(r) * ny + c));
    double u = static_cast<double>(h >> 11) * (1.0 / 9007199254740992.0);
    return u < density;
}

// ---------------------------------------------------------------------------
// Pattern presets. Each returns cell offsets relative to the pattern origin.
// ---------------------------------------------------------------------------
inline std::vector<std::pair<int, int> > preset_cells(const std::string &name, bool &ok) {
    ok = true;
    std::vector<std::pair<int, int> > c;

    if (name == "glider") {
        int p[5][2] = {{0,1},{1,2},{2,0},{2,1},{2,2}};
        for (int i = 0; i < 5; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "blinker") {
        int p[3][2] = {{0,0},{0,1},{0,2}};
        for (int i = 0; i < 3; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "toad") {
        int p[6][2] = {{0,1},{0,2},{0,3},{1,0},{1,1},{1,2}};
        for (int i = 0; i < 6; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "beacon") {
        int p[8][2] = {{0,0},{0,1},{1,0},{1,1},{2,2},{2,3},{3,2},{3,3}};
        for (int i = 0; i < 8; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "lwss") {
        // Lightweight spaceship. Travels horizontally, faster than a glider.
        int p[9][2] = {{0,1},{0,4},{1,0},{2,0},{2,4},{3,0},{3,1},{3,2},{3,3}};
        for (int i = 0; i < 9; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "r-pentomino") {
        int p[5][2] = {{0,1},{0,2},{1,0},{1,1},{2,1}};
        for (int i = 0; i < 5; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "acorn") {
        int p[7][2] = {{0,1},{1,3},{2,0},{2,1},{2,4},{2,5},{2,6}};
        for (int i = 0; i < 7; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else if (name == "gosper") {
        // Gosper glider gun. Emits a glider every 30 generations.
        int p[36][2] = {
            {0,24},{1,22},{1,24},{2,12},{2,13},{2,20},{2,21},{2,34},{2,35},
            {3,11},{3,15},{3,20},{3,21},{3,34},{3,35},
            {4,0},{4,1},{4,10},{4,16},{4,20},{4,21},
            {5,0},{5,1},{5,10},{5,14},{5,16},{5,17},{5,22},{5,24},
            {6,10},{6,16},{6,24},{7,11},{7,15},{8,12},{8,13}};
        for (int i = 0; i < 36; i++) c.push_back(std::make_pair(p[i][0], p[i][1]));
    } else {
        ok = false;
    }
    return c;
}

// ---------------------------------------------------------------------------
// Custom pattern from a plain text file.
// Live cells are O, o, *, X or 1. Everything else is dead.
// ---------------------------------------------------------------------------
inline std::vector<std::pair<int, int> > cells_from_file(const std::string &path, bool &ok) {
    std::vector<std::pair<int, int> > c;
    std::ifstream in(path.c_str());
    if (!in) {
        ok = false;
        return c;
    }
    ok = true;
    std::string line;
    int r = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] == '#') continue;
        for (std::size_t j = 0; j < line.size(); j++) {
            char ch = line[j];
            if (ch == 'O' || ch == 'o' || ch == '*' || ch == 'X' || ch == '1') {
                c.push_back(std::make_pair(r, static_cast<int>(j)));
            }
        }
        r++;
    }
    return c;
}

// ---------------------------------------------------------------------------
// Resolve the pattern into absolute global coordinates.
// Placement is computed from the global grid only, never from the rank count,
// so all three programs start from an identical grid.
//
// Note on "center": with an even number of ranks the row NX/2 is exactly a rank
// boundary, so a glider placed just above it will walk across the boundary and
// the halo exchange has to carry it. That is the whole point of the demo.
// ---------------------------------------------------------------------------
inline bool resolve_pattern(const GolConfig &cfg,
                            std::vector<std::pair<int, int> > &out_cells,
                            std::string &err) {
    out_cells.clear();

    if (cfg.pattern == "random") {
        return true;  // handled cell by cell during initialization
    }

    bool ok = false;
    std::vector<std::pair<int, int> > rel;

    if (cfg.pattern.compare(0, 5, "file:") == 0) {
        rel = cells_from_file(cfg.pattern.substr(5), ok);
        if (!ok) {
            err = "cannot read pattern file: " + cfg.pattern.substr(5);
            return false;
        }
    } else {
        rel = preset_cells(cfg.pattern, ok);
        if (!ok) {
            err = "unknown pattern: " + cfg.pattern;
            return false;
        }
    }

    int anchor_r = 0;
    int anchor_c = 0;
    if (cfg.place == "center") {
        // Six rows above the midpoint so a glider reaches the boundary quickly.
        anchor_r = cfg.nx / 2 - 6;
        anchor_c = cfg.ny / 2 - 6;
    } else if (cfg.place == "origin") {
        anchor_r = 1;
        anchor_c = 1;
    } else {
        std::istringstream ss(cfg.place);
        char comma = 0;
        if (!(ss >> anchor_r >> comma >> anchor_c) || comma != ',') {
            err = "bad --place value: " + cfg.place;
            return false;
        }
    }
    if (anchor_r < 0) anchor_r = 0;
    if (anchor_c < 0) anchor_c = 0;

    for (std::size_t i = 0; i < rel.size(); i++) {
        int r = (anchor_r + rel[i].first) % cfg.nx;
        int c = (anchor_c + rel[i].second) % cfg.ny;
        out_cells.push_back(std::make_pair(r, c));
    }
    return true;
}

// ---------------------------------------------------------------------------
// Frame dump. Header is the 4 byte magic GOL1 then nx and ny as int32.
// Frames follow as raw nx*ny bytes each. The reader works out the frame count
// from the file size, so nothing has to be patched at the end.
// ---------------------------------------------------------------------------
class FrameWriter {
public:
    FrameWriter() : f_(0) {}
    ~FrameWriter() { close(); }

    bool open(const std::string &path, int nx, int ny) {
        f_ = std::fopen(path.c_str(), "wb");
        if (!f_) return false;
        std::int32_t hdr[2];
        hdr[0] = nx;
        hdr[1] = ny;
        std::fwrite("GOL1", 1, 4, f_);
        std::fwrite(hdr, sizeof(std::int32_t), 2, f_);
        return true;
    }

    bool active() const { return f_ != 0; }

    void write(const Cell *data, std::size_t n) {
        if (f_) std::fwrite(data, 1, n, f_);
    }

    void close() {
        if (f_) {
            std::fclose(f_);
            f_ = 0;
        }
    }

private:
    std::FILE *f_;
    FrameWriter(const FrameWriter &);
    FrameWriter &operator=(const FrameWriter &);
};

// ---------------------------------------------------------------------------
// Command line
// ---------------------------------------------------------------------------
inline void print_usage(const char *prog) {
    std::fprintf(stderr,
        "usage: %s [options]\n"
        "  --nx N          global rows (default 10000)\n"
        "  --ny N          global columns (default 10000)\n"
        "  --steps N       generations (default 100)\n"
        "  --pattern P     glider | blinker | toad | beacon | lwss |\n"
        "                  r-pentomino | acorn | gosper | random |\n"
        "                  file:PATH   (default glider)\n"
        "  --place P       center | origin | ROW,COL (default center)\n"
        "  --density D     live fraction for --pattern random (default 0.15)\n"
        "  --seed N        seed for --pattern random (default 12345)\n"
        "  --out PATH      dump frames for visualization (slows the run down)\n"
        "  --every N       dump every Nth generation (default 1)\n"
        "  --no-halo       MPI only: skip the halo exchange. The simulation is\n"
        "                  then wrong on purpose, which is the point: it shows\n"
        "                  what the ranks cannot see without communication.\n",
        prog);
}

inline bool parse_args(int argc, char **argv, GolConfig &cfg, std::string &err) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        bool needs_value = (a != "--help" && a != "-h" && a != "--no-halo");
        if (needs_value && i + 1 >= argc) {
            err = "missing value for " + a;
            return false;
        }
        if (a == "--nx") cfg.nx = std::atoi(argv[++i]);
        else if (a == "--ny") cfg.ny = std::atoi(argv[++i]);
        else if (a == "--steps") cfg.steps = std::atoi(argv[++i]);
        else if (a == "--pattern") cfg.pattern = argv[++i];
        else if (a == "--place") cfg.place = argv[++i];
        else if (a == "--density") cfg.density = std::atof(argv[++i]);
        else if (a == "--seed") cfg.seed = std::strtoull(argv[++i], 0, 10);
        else if (a == "--out") cfg.out = argv[++i];
        else if (a == "--every") cfg.every = std::atoi(argv[++i]);
        else if (a == "--no-halo") cfg.no_halo = true;
        else if (a == "--help" || a == "-h") { print_usage(argv[0]); std::exit(0); }
        else { err = "unknown option: " + a; return false; }
    }
    if (cfg.nx < 3 || cfg.ny < 3) { err = "grid must be at least 3x3"; return false; }
    if (cfg.steps < 0) { err = "--steps must not be negative"; return false; }
    if (cfg.every < 1) cfg.every = 1;
    return true;
}

#endif  // GOL_COMMON_HPP
