// Conway's Game of Life, serial reference implementation.
// Boundary is fully periodic (a torus) in both directions.

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "gol_common.hpp"

int main(int argc, char **argv) {
    GolConfig cfg;
    std::string err;
    if (!parse_args(argc, argv, cfg, err)) {
        std::fprintf(stderr, "error: %s\n", err.c_str());
        return 1;
    }

    const int nx = cfg.nx;
    const int ny = cfg.ny;

    std::vector<Cell> grid(static_cast<std::size_t>(nx) * ny, 0);
    std::vector<Cell> next(static_cast<std::size_t>(nx) * ny, 0);

    if (cfg.pattern == "random") {
        for (int i = 0; i < nx; i++)
            for (int j = 0; j < ny; j++)
                grid[static_cast<std::size_t>(i) * ny + j] =
                    random_cell(cfg.seed, nx, ny, i, j, cfg.density) ? 1 : 0;
    } else {
        std::vector<std::pair<int, int> > cells;
        if (!resolve_pattern(cfg, cells, err)) {
            std::fprintf(stderr, "error: %s\n", err.c_str());
            return 1;
        }
        for (std::size_t k = 0; k < cells.size(); k++)
            grid[static_cast<std::size_t>(cells[k].first) * ny + cells[k].second] = 1;
    }

    FrameWriter fw;
    if (!cfg.out.empty() && !fw.open(cfg.out, nx, ny)) {
        std::fprintf(stderr, "error: cannot open %s for writing\n", cfg.out.c_str());
        return 1;
    }
    if (fw.active()) fw.write(&grid[0], grid.size());

    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    for (int step = 0; step < cfg.steps; step++) {
        for (int i = 0; i < nx; i++) {
            const int im = (i - 1 + nx) % nx;
            const int ip = (i + 1) % nx;
            for (int j = 0; j < ny; j++) {
                const int jm = (j - 1 + ny) % ny;
                const int jp = (j + 1) % ny;

                int n = grid[static_cast<std::size_t>(im) * ny + jm]
                      + grid[static_cast<std::size_t>(im) * ny + j]
                      + grid[static_cast<std::size_t>(im) * ny + jp]
                      + grid[static_cast<std::size_t>(i)  * ny + jm]
                      + grid[static_cast<std::size_t>(i)  * ny + jp]
                      + grid[static_cast<std::size_t>(ip) * ny + jm]
                      + grid[static_cast<std::size_t>(ip) * ny + j]
                      + grid[static_cast<std::size_t>(ip) * ny + jp];

                const Cell cell = grid[static_cast<std::size_t>(i) * ny + j];
                next[static_cast<std::size_t>(i) * ny + j] =
                    (n == 3 || (cell && n == 2)) ? 1 : 0;
            }
        }
        grid.swap(next);

        if (fw.active() && ((step + 1) % cfg.every == 0)) fw.write(&grid[0], grid.size());
    }

    std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(end - start).count();

    // Counting the survivors also stops the optimizer from deleting the whole
    // simulation, since otherwise nothing ever reads the final grid.
    long long alive = 0;
    for (std::size_t k = 0; k < grid.size(); k++) alive += grid[k];

    fw.close();

    std::printf("Serial        %dx%d steps=%d  time=%.3f ms  alive=%lld\n",
                nx, ny, cfg.steps, ms, alive);
    return 0;
}
