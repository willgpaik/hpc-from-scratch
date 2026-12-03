# Episode 9: GPU Scheduling in Slurm with GRES

Config files and scripts for [Episode 9 of HPC From Scratch](https://theloginnode.com/posts/hpc-from-scratch-09/) ([Korean](https://theloginnode.com/ko/posts/hpc-from-scratch-09/)).
The blog post explains what each piece does and why. This directory holds the files and the order to apply them.

## Files

| File | Purpose |
|------|---------|
| `configs/gres.conf` | `/etc/slurm/gres.conf` on corsair-01: ties the GPU GRES to `/dev/nvidia0` |
| `configs/slurm_gpu_excerpt.conf` | GPU-related `slurm.conf` lines to merge into the full file from `ep05-slurm` |
| `scripts/check_gpu_isolation.sh` | Checks GRES allocation and cgroup device isolation from the login node |
| `scripts/gpu_matmul.py` | Times a 4096 x 4096 matrix multiply in FP32 and FP64 |
| `scripts/gpu_matmul.sbatch` | Runs `gpu_matmul.py` in an Apptainer image through Slurm |
| `scripts/check_bf16.py` | Shows whether BF16 is supported in hardware or only emulated |

## Before You Start

1. The driver is loaded and uses the open kernel modules:

   ```bash
   [wpaik@corsair-01 ~]$ cat /proc/driver/nvidia/version   # first line should say "Open Kernel Module"
   [wpaik@corsair-01 ~]$ nvidia-smi -L
   ```

2. Persistence is on. Driver packages from NVIDIA's repository enable it. The `.run` installer does not (see Troubleshooting).

   ```bash
   [wpaik@corsair-01 ~]$ systemctl is-active nvidia-persistenced
   [wpaik@corsair-01 ~]$ nvidia-smi --query-gpu=persistence_mode --format=csv
   ```

3. The device file exists:

   ```bash
   [wpaik@corsair-01 ~]$ ls -l /dev/nvidia0
   ```

4. `ConstrainDevices=yes` is set in `cgroup.conf` (Episode 5). The default is `no`, and then jobs without `--gres` can still use the GPU.

   ```bash
   [wpaik@corsair-01 ~]$ grep -i constraindevices /etc/slurm/cgroup.conf
   ```

## Setup Order

> **Warning:** the driver install ends with a reboot of the GPU node. Drain it first if jobs are running.

1. Install the driver from NVIDIA's package repository on the GPU node (Rocky Linux 10):

   ```bash
   [wpaik@corsair-01 ~]$ sudo dnf install epel-release
   [wpaik@corsair-01 ~]$ sudo dnf install kernel-devel-matched kernel-headers
   [wpaik@corsair-01 ~]$ sudo dnf config-manager --add-repo \
       https://developer.download.nvidia.com/compute/cuda/repos/rhel10/x86_64/cuda-rhel10.repo
   [wpaik@corsair-01 ~]$ sudo dnf clean expire-cache
   [wpaik@corsair-01 ~]$ sudo dnf install nvidia-open
   [wpaik@corsair-01 ~]$ sudo reboot
   ```

   If the node has a `.run` driver, remove it first with `sudo nvidia-uninstall`.

2. Copy `configs/gres.conf` to `/etc/slurm/gres.conf` on corsair-01.

3. Merge `configs/slurm_gpu_excerpt.conf` into `/etc/slurm/slurm.conf` on arbiter. Every node needs the same `slurm.conf`, including the login node. Copy it out and tell the daemons to reread it:

   ```bash
   [wpaik@arbiter ansible]$ ansible head:compute -b -m copy -a "src=/etc/slurm/slurm.conf dest=/etc/slurm/slurm.conf"
   [root@arbiter ~]# scontrol reconfigure
   ```

   `scontrol reconfigure` applies a GPU `Type` change only if every affected `slurmd` is responding. If one is not, restart `slurmctld` on arbiter and `slurmd` on the nodes instead.

After the final step, verify:

```bash
[wpaik@corsair-01 ~]$ sudo slurmd -G                     # should show Type=gtx_1660_super File=/dev/nvidia0
[wpaik@carrier ep09-gpu]$ ./scripts/check_gpu_isolation.sh
```

## Running the Benchmark

```bash
[wpaik@carrier ep09-gpu]$ cd scripts
[wpaik@carrier scripts]$ sbatch gpu_matmul.sbatch
[wpaik@carrier scripts]$ IMAGE=/shared/containers/pytorch/pytorch_latest.sif sbatch gpu_matmul.sbatch
```

Results on corsair-01 (GTX 1660 SUPER):

| Image | PyTorch | CUDA | FP32 (GFLOPS) | FP64 (GFLOPS) |
|---|---|---|---|---|
| `pytorch/pytorch:latest` | 2.2.1 | 12.1 | 4774.6 | 170.9 |
| `pytorch/pytorch:2.15.0-cuda13.4-cudnn9-devel` | 2.15.0 | 13.4 | 2906.9 | 171.7 |

The FP32 gap comes from the default kernel cuBLAS 13 picks on this GPU. Details and a standalone reproduction: [cublas13-sm75-sgemm-regression](https://github.com/willgpaik/cublas13-sm75-sgemm-regression).

## Container Images

`pytorch/pytorch:latest` on Docker Hub is an old image (PyTorch 2.2.1, CUDA 12.1). Pull a pinned tag and put the version in the file name:

```bash
[wpaik@corsair-01 ~]$ apptainer pull /shared/containers/pytorch/pytorch_2.15.0-cuda13.4-cudnn9-devel.sif \
    docker://pytorch/pytorch:2.15.0-cuda13.4-cudnn9-devel
```

Keep the CUDA version inside the image at or below the `CUDA UMD Version` in the host's `nvidia-smi` header (13.5 on corsair-01). When you check an image from a shell with a conda environment active, add `--cleanenv`, or the container sees your host environment.

## Upgrading the Driver

```bash
[root@arbiter ~]# scontrol update nodename=corsair-01 state=drain reason="driver update"
[wpaik@corsair-01 ~]$ sudo dnf update
[wpaik@corsair-01 ~]$ sudo reboot
```

After the reboot, check that DKMS rebuilt the module, that persistence is still on, and that the GRES is back, then return the node to service:

```bash
[wpaik@corsair-01 ~]$ cat /proc/driver/nvidia/version
[wpaik@corsair-01 ~]$ nvidia-smi --query-gpu=persistence_mode --format=csv
[wpaik@corsair-01 ~]$ sudo slurmd -G
[root@arbiter ~]# scontrol update nodename=corsair-01 state=resume
```

## Optional Tuning

Not applied on this cluster. See section 7 of the blog post for why they matter.

| Setting | Where | What it does |
|---|---|---|
| `DefMemPerNode`, `DefMemPerCPU`, or `DefMemPerGPU` | `PartitionName=gpu` in `slurm.conf` | Default memory for jobs that do not set `--mem`. Without one, a job gets the whole node. Pick only one. |
| `TRESBillingWeights="CPU=1.0,GRES/gpu=4.0"` | `PartitionName=gpu` in `slurm.conf` | Counts GPU time in billing, which fair share uses |
| `MaxTRESPerUser=gres/gpu=1` | QOS, through `sacctmgr modify qos <name> set ...` | Caps how many GPUs one user can hold |

## Troubleshooting

**corsair-01 keeps going to `DRAIN`**

Check `sinfo -R`. On a `.run` driver install, `nvidia-persistenced` is installed but not started at boot. Set it up from the driver's sample init scripts:

```bash
[wpaik@corsair-01 ~]$ sudo cp /usr/share/doc/NVIDIA_GLX-1.0/samples/nvidia-persistenced-init.tar.bz2 .
[wpaik@corsair-01 ~]$ sudo chown $USER:$USER nvidia-persistenced-init.tar.bz2
[wpaik@corsair-01 ~]$ tar -xf nvidia-persistenced-init.tar.bz2
[wpaik@corsair-01 ~]$ chmod +x nvidia-persistenced-init/install.sh
[wpaik@corsair-01 ~]$ sudo ./nvidia-persistenced-init/install.sh
[root@arbiter ~]# scontrol update nodename=corsair-01 state=resume
```

**`/dev/nvidia0` does not exist after a reboot**

```bash
[wpaik@corsair-01 ~]$ sudo nvidia-modprobe -c 0 -u
```

**corsair-01 shows `INVALID` or `DRAINED` after a GRES change**

The type or count in `slurm.conf` does not match `gres.conf`. Compare:

```bash
[wpaik@corsair-01 ~]$ sudo slurmd -G
[wpaik@carrier ~]$ scontrol show node corsair-01 | grep -i -E "gres|reason"
```

**slurmd will not start: "We were configured to autodetect nvml functionality..."**

Slurm was built without NVML. Use `AutoDetect=nvidia` or an explicit `File=` line, as in `configs/gres.conf`.

**`check_gpu_isolation.sh` warns that the GPU is visible without `--gres`**

Set `ConstrainDevices=yes` in `/etc/slurm/cgroup.conf` on the GPU node, then restart `slurmd` there.

**A script that reads `CUDA Version:` from `nvidia-smi` broke after a driver update**

Newer drivers print `CUDA UMD Version:` and `KMD Version:`. Use a query field instead:

```bash
[wpaik@corsair-01 ~]$ nvidia-smi --query-gpu=name,memory.total,kmd_version --format=csv
```

**PyTorch in the container is older than expected**

You probably pulled `pytorch/pytorch:latest`. Pull a pinned tag (see Container Images).
