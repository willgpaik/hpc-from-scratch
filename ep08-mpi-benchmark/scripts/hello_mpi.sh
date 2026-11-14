#!/bin/bash
#SBATCH -p cpu
#SBATCH -J hello-mpi
#SBATCH -N 2
#SBATCH --ntasks-per-node=4
#SBATCH --hint=nomultithread
#SBATCH -t 5:00

# The first thing to run on any new MPI setup. Not because hello world is
# interesting, but because the hostnames prove the ranks reached both nodes.
# Every benchmark after this is meaningless if they did not.

module load openmpi

REPO=${REPO:-$SLURM_SUBMIT_DIR}
cd "$REPO/src" && make || exit 1

srun --mpi=pmix $REPO/src/hello_mpi

# Expect ranks 0-3 on the first node and 4-7 on the second. Slurm hands out
# ranks in blocks by default. Output order will be scrambled, since every rank
# writes to stdout independently.
