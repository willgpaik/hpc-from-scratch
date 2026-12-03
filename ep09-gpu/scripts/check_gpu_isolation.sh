#!/bin/bash
# Run from the login node. Checks that Slurm hands out the GPU through GRES
# and that cgroups hide it from jobs that did not request it.
# Usage: ./check_gpu_isolation.sh [node] [partition]
NODE=${1:-corsair-01}
PART=${2:-gpu}

echo "== GRES on partition ${PART} =="
sinfo -N -p "${PART}" -o "%N %G %t"

echo
echo "== Job with --gres=gpu:1 (expect a GPU) =="
srun -p "${PART}" -w "${NODE}" --gres=gpu:1 nvidia-smi -L

echo
echo "== CUDA_VISIBLE_DEVICES set by Slurm =="
srun -p "${PART}" -w "${NODE}" --gres=gpu:1 printenv CUDA_VISIBLE_DEVICES

echo
echo "== Job without --gres (expect no GPU) =="
out=$(srun -p "${PART}" -w "${NODE}" nvidia-smi -L 2>&1)
echo "${out}"
if echo "${out}" | grep -q "^GPU "; then
    echo "WARNING: the GPU is visible without --gres. Check ConstrainDevices=yes in cgroup.conf."
    exit 1
fi
echo "OK: the GPU is hidden from jobs that did not request it."
