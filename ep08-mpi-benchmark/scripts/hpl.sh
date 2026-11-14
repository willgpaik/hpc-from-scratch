#!/bin/bash
#SBATCH -p cpu
#SBATCH -J hpl
#SBATCH -N 2
#SBATCH --ntasks-per-node=4
#SBATCH --hint=nomultithread
#SBATCH -t 1:30:00

# Two nodes, 8 ranks, one per physical core.
# For the single node run: -N 1, --ntasks-per-node=4, and HPL_1node.dat.
#
# --hint=nomultithread is not optional on nodes with SMT. Without it srun
# packs two ranks onto each physical core and splits them unevenly across
# nodes, which cost this cluster half its throughput.

module load openmpi

# One rank per core means the BLAS library gets one thread per rank. A serial
# OpenBLAS build ignores these, but they keep the script correct if you ever
# link a threaded build.
export OMP_NUM_THREADS=1
export OPENBLAS_NUM_THREADS=1

REPO=${REPO:-$SLURM_SUBMIT_DIR}

# For the single node run:
#   sbatch -N 1 --export=ALL,DAT=HPL_1node.dat scripts/hpl.sh
DAT=${DAT:-HPL_2node.dat}
cp $REPO/configs/$DAT ./HPL.dat
HPL=${HPL:-/shared/benchmark/hpl-2.3}
srun --mpi=pmix --cpu-bind=cores $HPL/bin/linux/xhpl

# Add ",verbose" to --cpu-bind on the first run to confirm each rank landed
# on its own physical core.
