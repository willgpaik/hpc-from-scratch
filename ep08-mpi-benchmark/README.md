# Episode 8: Running MPI Jobs and Benchmarking the Cluster

Job scripts, HPL input files, and benchmark source code for [Episode 8 of HPC From Scratch](https://theloginnode.com/posts/hpc-from-scratch-08/).
The blog post covers what each piece does and why. This directory is the source of the scripts.

## Files

| File | Purpose |
|------|---------|
| `src/hello_mpi.cpp` | Minimal MPI program, prints rank and hostname |
| `src/gol_common.hpp` | Shared CLI parsing, pattern presets, frame dump format |
| `src/gol_serial.cpp` | Game of Life, single core reference |
| `src/gol_openmp.cpp` | Game of Life, threads within one node |
| `src/gol_mpi.cpp` | Game of Life, MPI + OpenMP with halo exchange |
| `src/Makefile` | Builds all three Game of Life variants at `-O3` |
| `configs/HPL_1node.dat` | HPL input for 1 node, 4 ranks |
| `configs/HPL_2node.dat` | HPL input for 2 nodes, 8 ranks |
| `configs/Make.linux` | HPL build config, with paths to set |
| `scripts/hello_mpi.sh` | Confirms ranks land on separate nodes |
| `scripts/osu_pt2pt.sh` | Runs osu_latency, osu_bw, osu_bibw across 2 nodes |
| `scripts/hpl.sh` | Runs xhpl, one node or two |
| `scripts/gol_bench.sh` | Grid size sweep across all three variants |
| `scripts/gol_visual.sh` | Halo on/off runs plus GIF rendering |
| `tools/gol_animate.py` | Renders one frame dump as a GIF |
| `tools/gol_compare_gif.py` | Renders two frame dumps side by side |
| `tools/make_hpl_dat.py` | Generates an HPL.dat from node count, cores and RAM |
| `tools/plot_ep8.py` | Parses benchmark output into SVG charts |
| `tools/requirements.txt` | Python packages for the tools above |

## Before You Start

1. **Confirm OpenMPI was built against an external PMIx.** OpenMPI 5.x dropped PMI and PMI-2, so PMIx is the only option.

```bash
[wpaik@carrier ~]$ module load openmpi
[wpaik@carrier ~]$ ompi_info | grep -i pmix
```

2. **Confirm Slurm speaks PMIx too.** If `pmix` is missing from this list, Slurm needs rebuilding before anything here works.

```bash
[wpaik@carrier ~]$ srun --mpi=list
```

3. **Check your Slurm version.** Releases 22.05 through 23.11 stopped passing `--cpus-per-task` down to `srun`, and 24.05 reverted it. The scripts here set `SRUN_CPUS_PER_TASK` explicitly so they behave the same either way.

```bash
[wpaik@carrier ~]$ sinfo --version
```

4. **Know your physical core count, not the logical one.** These nodes present 8 logical CPUs from 4 physical cores. Sizing MPI ranks off `nproc` will oversubscribe every core.

```bash
[wpaik@interceptor-01 ~]$ lscpu | grep -E 'Core|Thread|^CPU\(s\)'
```

## Build

```bash
[wpaik@carrier ~]$ module load openmpi
[wpaik@carrier ~]$ cd src && make
```

Set `ARCH=-march=native` only if the login node and the compute nodes are the same CPU.

## Run Order

```bash
[wpaik@carrier ~]$ sbatch scripts/hello_mpi.sh     # ranks land on 2 nodes?
[wpaik@carrier ~]$ sbatch scripts/osu_pt2pt.sh     # what does the network do?
[wpaik@carrier ~]$ sbatch scripts/hpl.sh           # what do the CPUs do?
[wpaik@carrier ~]$ sbatch scripts/gol_bench.sh     # when is a 2nd node worth it?
[wpaik@carrier ~]$ sbatch scripts/gol_visual.sh    # what does halo exchange do?
```

Then turn the output into charts:

```bash
[wpaik@carrier ~]$ python3 tools/plot_ep8.py \
    --osu slurm-<JOBID>.out \
    --hpl hpl_1node.out:"1 node, 4 ranks" hpl_2node.out:"2 nodes, 8 ranks" \
    --gol gol_bench.out gol_halo.out \
    --outdir figures
```

## Sizing HPL

`HPL.dat` is positional: xhpl reads values by line number, so hand-editing it is
easy to get subtly wrong. `tools/make_hpl_dat.py` writes a complete one from
three numbers. Standard library only, so it runs without the venv.

```bash
[wpaik@carrier ~]$ python3 tools/make_hpl_dat.py \
    --nodes 2 --cores-per-node 4 --mem-per-node 16 \
    --fraction 0.735 --expect-gflops 115 -o HPL.dat
```

It prints the matrix footprint, the headroom left on each node, and an estimated
runtime for your `#SBATCH -t`. It warns when the rank count has no good
factorization, and when the fraction leaves too little memory for the OS.

The two values that matter:

```
N   = sqrt(total_cluster_RAM_bytes * fraction / 8), rounded to a multiple of NB
P*Q = total PHYSICAL cores, with P <= Q
```

Pass physical cores, not logical CPUs. On a node with SMT, `nproc` reports twice
the number you want, and sizing the grid off that cost this cluster more than
half its throughput: the same `HPL.dat` scored 108 GFLOPS under `mpirun` and
51 GFLOPS under `srun` without `--hint=nomultithread`.

`--fraction` defaults to 0.8, the usual target. The files in `configs/` were
generated with 0.735, which leaves more headroom on a 16 GB node. Lower it
further if the node has little free memory; a node that swaps is benchmarking
its SSD.

> **Note:** There used to be a widely linked HPL.dat generator hosted by Advanced
> Clustering. The article still exists but its calculator no longer renders, which
> is why this script is here.

## Reading the Benchmarks

**A benchmark that runs clean is not a benchmark that ran correctly.** Know your hardware ceiling before you look at the output. 1GbE cannot exceed 125 MB/s, so any bandwidth number above that means the ranks never left the node.

```bash
# always the first check
[wpaik@carrier ~]$ srun --mpi=pmix hostname
```

Two different hostnames or the measurement is of shared memory.

## Troubleshooting

**Bandwidth or latency results are impossibly good**

Ranks landed on one node and MPI used shared memory. Request two nodes with one rank each.

```bash
[wpaik@carrier ~]$ srun --mpi=pmix -N 2 --ntasks-per-node=1 hostname
```

**`Invalid processes count or distribution`**

Most OSU pt2pt tests take exactly two ranks. Call the individual binary rather than the category runner in `bin/`.

```bash
[wpaik@carrier ~]$ srun --mpi=pmix -N 2 --ntasks-per-node=1 \
    <OSU_PREFIX>/libexec/osu-micro-benchmarks/mpi/pt2pt/osu_latency
```

**Only three files in `bin/` after installing OSU**

Not a broken install. The benchmarks are under `libexec/`, where every test name is a symlink to one binary. Note that `bin/omb_pt2pt` and the `libexec` file of the same name are different programs.

```bash
[wpaik@carrier ~]$ ls <OSU_PREFIX>/libexec/osu-micro-benchmarks/mpi/pt2pt/
```

**OpenMP threads all land on one core**

Slurm 22.05 stopped passing `--cpus-per-task` through to `srun`.

```bash
export SRUN_CPUS_PER_TASK=$SLURM_CPUS_PER_TASK
```

**HPL runs but GFLOPS is far below expectations**

Check rank placement before touching `HPL.dat`.

```bash
[wpaik@carrier ~]$ srun -p cpu -N 2 -n 8 --hint=nomultithread \
    bash -c 'echo "$(hostname) $(taskset -cp $$)"' | sort
```

Four ranks per node on even-numbered logical CPUs is correct. Consecutive CPU numbers mean two ranks are sharing one physical core.

**Game of Life timings look wrong after adding `--out`**

Frame dumping runs an `MPI_Gatherv` and a file write every generation, inside the timed loop. Never benchmark with `--out` set.

## Cluster Reference

| Hostname | Role | Cores |
|----------|------|-------|
| carrier | Login node | build here |
| interceptor-01 | CPU compute | 4 physical, 8 logical |
| interceptor-02 | CPU compute | 4 physical, 8 logical |

Interconnect: 1 Gigabit Ethernet. OS: Rocky Linux 10. OpenMPI 5.0.9, GCC 12.5.0, Slurm 25.11.1.

---

Part of [HPC From Scratch](https://github.com/willgpaik/hpc-from-scratch).
