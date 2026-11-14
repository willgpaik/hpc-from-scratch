#!/bin/bash
#SBATCH -p cpu
#SBATCH -J gol-visual
#SBATCH -N 2
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=4
#SBATCH --hint=nomultithread
#SBATCH --mem=4gb
#SBATCH -t 20:00

# Runs the same simulation twice, once exchanging halo rows normally and once
# with --no-halo, then renders both.
#
# With 2 ranks the slab boundary sits at row NX/2, and the default "center"
# placement drops the glider six rows above it. The glider walks straight into
# the boundary, which is where the two runs part company.
#
# These runs dump a frame every generation, which costs an MPI_Gatherv and a
# file write per step inside the timed loop. Do not read the timings here as
# benchmark numbers. Use gol_bench.sh for that.

module load openmpi
REPO=${REPO:-$SLURM_SUBMIT_DIR}
cd "$REPO/src" && make || exit 1

export SRUN_CPUS_PER_TASK=$SLURM_CPUS_PER_TASK
export OMP_NUM_THREADS=4

NX=${NX:-120}
NY=${NY:-120}
STEPS=${STEPS:-240}
ARGS="--nx $NX --ny $NY --steps $STEPS --pattern glider"

echo "=== 1. Halo exchange on (correct) ==="
srun --mpi=pmix -N 2 -n 2 -c 4 $REPO/src/gol_mpi $ARGS --out crossing_halo.gol

echo
echo "=== 2. Halo exchange off (deliberately wrong) ==="
srun --mpi=pmix -N 2 -n 2 -c 4 $REPO/src/gol_mpi $ARGS --no-halo --out crossing_nohalo.gol

# PLACEHOLDER: activate the venv holding numpy, pillow and matplotlib
. <PATH_TO_VENV>/bin/activate

python3 $REPO/tools/gol_animate.py crossing_halo.gol -o crossing.gif \
    --ranks 2 --scale 5 --fps 12

python3 $REPO/tools/gol_compare_gif.py crossing_halo.gol crossing_nohalo.gol \
    -o compare.gif --ranks 2 --scale 5 --fps 12 \
    --labels "halo exchange on" "halo exchange off"
