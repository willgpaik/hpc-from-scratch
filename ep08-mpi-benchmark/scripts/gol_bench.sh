#!/bin/bash
#SBATCH -p cpu
#SBATCH -J gol-bench
#SBATCH -N 2
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=4
#SBATCH --hint=nomultithread
#SBATCH --mem=4gb
#SBATCH -t 2:00:00

# Sweeps grid size across all three variants. The point is to find where the
# second node starts paying for itself: below some grid size the halo exchange
# costs more than the extra cores save.
#
# Do not pass --out here. Frame dumping happens inside the timed loop.

module load openmpi

REPO=${REPO:-$SLURM_SUBMIT_DIR}
cd "$REPO/src" && make || exit 1

# Slurm 22.05 through 23.11 do not pass --cpus-per-task down to srun.
export SRUN_CPUS_PER_TASK=$SLURM_CPUS_PER_TASK
export OMP_PLACES=cores
export OMP_PROC_BIND=close

STEPS=${STEPS:-100}
SIZES=${SIZES:-"120 250 500 1000 2000 5000 10000"}

for N in $SIZES; do
    ARGS="--nx $N --ny $N --steps $STEPS --pattern glider"
    OMP_NUM_THREADS=1 srun -N 1 -n 1 -c 1 $REPO/src/gol_serial $ARGS
    OMP_NUM_THREADS=4 srun -N 1 -n 1 -c 4 $REPO/src/gol_openmp $ARGS
    OMP_NUM_THREADS=4 srun --mpi=pmix -N 2 -n 2 -c 4 $REPO/src/gol_mpi $ARGS
done

# The alive counts must match across all three variants at every size. If they
# do not, the versions are not solving the same problem and the timings are
# not comparable.
