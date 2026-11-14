// Conway's Game of Life, MPI + OpenMP hybrid.
//
// The grid is cut into horizontal slabs, one per rank. Each rank keeps two
// extra rows, one above its slab and one below, called halo rows. Those rows
// belong to the neighbouring ranks and have to be re-fetched every generation,
// which is the only communication in the whole program.
//
// The boundary is periodic in both directions, matching the serial and OpenMP
// versions exactly, so all three produce an identical live cell count.

#include <mpi.h>
#include <omp.h>

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "gol_common.hpp"

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);

    int rank = 0;
    int nranks = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    GolConfig cfg;
    std::string err;
    if (!parse_args(argc, argv, cfg, err)) {
        if (rank == 0) std::fprintf(stderr, "error: %s\n", err.c_str());
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    const int nx = cfg.nx;
    const int ny = cfg.ny;

    if (nranks > nx) {
        if (rank == 0)
            std::fprintf(stderr, "error: %d ranks for only %d rows\n", nranks, nx);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    int row0 = 0;
    int local_nx = 0;
    row_range(nx, nranks, rank, row0, local_nx);

    // Rows 1 .. local_nx are owned. Row 0 and row local_nx+1 are halos.
    const std::size_t stride = static_cast<std::size_t>(ny);
    std::vector<Cell> grid(static_cast<std::size_t>(local_nx + 2) * stride, 0);
    std::vector<Cell> next(static_cast<std::size_t>(local_nx + 2) * stride, 0);

    if (cfg.pattern == "random") {
        for (int i = 0; i < local_nx; i++)
            for (int j = 0; j < ny; j++)
                grid[static_cast<std::size_t>(i + 1) * stride + j] =
                    random_cell(cfg.seed, nx, ny, row0 + i, j, cfg.density) ? 1 : 0;
    } else {
        std::vector<std::pair<int, int> > cells;
        if (!resolve_pattern(cfg, cells, err)) {
            if (rank == 0) std::fprintf(stderr, "error: %s\n", err.c_str());
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        // Every rank resolves the same global pattern and keeps only the cells
        // that land inside its own slab.
        for (std::size_t k = 0; k < cells.size(); k++) {
            int gr = cells[k].first;
            if (gr >= row0 && gr < row0 + local_nx)
                grid[static_cast<std::size_t>(gr - row0 + 1) * stride + cells[k].second] = 1;
        }
    }

    // Periodic in the row direction, so there is no special case at the edges
    // and every halo row is refreshed every generation.
    const int up = (rank - 1 + nranks) % nranks;
    const int down = (rank + 1) % nranks;

    // Frame dumping needs the whole grid on rank 0.
    std::vector<int> counts;
    std::vector<int> displs;
    std::vector<Cell> full;
    FrameWriter fw;
    const bool dumping = !cfg.out.empty();

    if (dumping) {
        counts.resize(nranks);
        displs.resize(nranks);
        int off = 0;
        for (int r = 0; r < nranks; r++) {
            int s = 0, c = 0;
            row_range(nx, nranks, r, s, c);
            counts[r] = c * ny;
            displs[r] = off;
            off += counts[r];
        }
        if (rank == 0) {
            full.resize(static_cast<std::size_t>(nx) * stride);
            if (!fw.open(cfg.out, nx, ny)) {
                std::fprintf(stderr, "error: cannot open %s for writing\n", cfg.out.c_str());
                MPI_Abort(MPI_COMM_WORLD, 1);
            }
        }
    }

    // Local lambda-free helper: gather and write one frame.
    #define GOL_DUMP_FRAME()                                                     \
        do {                                                                     \
            MPI_Gatherv(&grid[stride], local_nx * ny, MPI_UNSIGNED_CHAR,          \
                        rank == 0 ? &full[0] : 0,                                 \
                        rank == 0 ? &counts[0] : 0,                               \
                        rank == 0 ? &displs[0] : 0,                               \
                        MPI_UNSIGNED_CHAR, 0, MPI_COMM_WORLD);                    \
            if (rank == 0) fw.write(&full[0], full.size());                       \
        } while (0)

    if (dumping) GOL_DUMP_FRAME();

    MPI_Barrier(MPI_COMM_WORLD);
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    for (int step = 0; step < cfg.steps; step++) {
        // The halo exchange. Two rows per rank per generation, and it is the
        // only communication in the program. With --no-halo it is skipped and
        // the halo rows stay empty forever, so each rank behaves as if the
        // universe simply ended at the edge of its own slab.
        if (!cfg.no_halo) {
            // Send my top owned row up, receive my bottom halo from below.
            MPI_Sendrecv(&grid[1 * stride], ny, MPI_UNSIGNED_CHAR, up, 0,
                         &grid[static_cast<std::size_t>(local_nx + 1) * stride], ny,
                         MPI_UNSIGNED_CHAR, down, 0,
                         MPI_COMM_WORLD, MPI_STATUS_IGNORE);

            // Send my bottom owned row down, receive my top halo from above.
            MPI_Sendrecv(&grid[static_cast<std::size_t>(local_nx) * stride], ny,
                         MPI_UNSIGNED_CHAR, down, 1,
                         &grid[0], ny, MPI_UNSIGNED_CHAR, up, 1,
                         MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }

        #pragma omp parallel for schedule(static)
        for (int i = 1; i <= local_nx; i++) {
            const std::size_t rm = static_cast<std::size_t>(i - 1) * stride;
            const std::size_t rc = static_cast<std::size_t>(i) * stride;
            const std::size_t rp = static_cast<std::size_t>(i + 1) * stride;
            for (int j = 0; j < ny; j++) {
                const int jm = (j - 1 + ny) % ny;
                const int jp = (j + 1) % ny;

                int n = grid[rm + jm] + grid[rm + j] + grid[rm + jp]
                      + grid[rc + jm]                + grid[rc + jp]
                      + grid[rp + jm] + grid[rp + j] + grid[rp + jp];

                const Cell cell = grid[rc + j];
                next[rc + j] = (n == 3 || (cell && n == 2)) ? 1 : 0;
            }
        }
        grid.swap(next);

        if (dumping && ((step + 1) % cfg.every == 0)) GOL_DUMP_FRAME();
    }

    MPI_Barrier(MPI_COMM_WORLD);
    std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(end - start).count();

    long long local_alive = 0;
    #pragma omp parallel for reduction(+:local_alive) schedule(static)
    for (int i = 1; i <= local_nx; i++)
        for (int j = 0; j < ny; j++)
            local_alive += grid[static_cast<std::size_t>(i) * stride + j];

    long long alive = 0;
    MPI_Reduce(&local_alive, &alive, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        fw.close();
        std::printf("MPI + OpenMP  %dx%d steps=%d  ranks=%d  threads=%d  halo=%s  time=%.3f ms  alive=%lld\n",
                    nx, ny, cfg.steps, nranks, omp_get_max_threads(),
                    cfg.no_halo ? "OFF" : "on", ms, alive);
        if (cfg.no_halo && nranks > 1)
            std::printf("              (--no-halo: this result is deliberately wrong)\n");
    }

    #undef GOL_DUMP_FRAME

    MPI_Finalize();
    return 0;
}
