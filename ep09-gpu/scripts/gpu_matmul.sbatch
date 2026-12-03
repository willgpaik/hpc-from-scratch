#!/bin/bash
#SBATCH --job-name=gpu-matmul
#SBATCH --partition=gpu
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --gres=gpu:1
#SBATCH --time=00:10:00
#SBATCH --output=gpu_matmul_%j.out

# Pin the image by tag. pytorch/pytorch:latest is an old image (PyTorch 2.2.1).
# Override at submit time: IMAGE=/path/to/other.sif sbatch gpu_matmul.sbatch
IMAGE=${IMAGE:-/shared/containers/pytorch/pytorch_2.15.0-cuda13.4-cudnn9-devel.sif}

echo "Image: ${IMAGE}"
apptainer exec --nv "${IMAGE}" python3 -c "import torch; print('PyTorch', torch.__version__, 'CUDA', torch.version.cuda)"
apptainer exec --nv "${IMAGE}" python3 gpu_matmul.py
