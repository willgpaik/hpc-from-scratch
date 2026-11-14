#!/bin/bash
#SBATCH -p cpu
#SBATCH -J osu-pt2pt
#SBATCH -N 2
#SBATCH --ntasks-per-node=1
#SBATCH --hint=nomultithread
#SBATCH -t 30:00

# Two nodes, one rank each. The pt2pt latency and bandwidth tests take exactly
# two processes, and one rank per node is what forces the traffic onto the
# network instead of into shared memory.

module load openmpi

# PLACEHOLDER: set this to your OSU install prefix
OMB=<YOUR_OSU_PREFIX>/libexec/osu-micro-benchmarks/mpi/pt2pt

srun --mpi=pmix hostname    # must print two different hostnames

# Call the binaries directly. The runner in bin/ executes the whole category
# at one rank count, so some of its tests always fail.
srun --mpi=pmix $OMB/osu_latency
srun --mpi=pmix $OMB/osu_bw
srun --mpi=pmix $OMB/osu_bibw

# Sanity check before believing any of it: 1GbE cannot exceed 125 MB/s.
