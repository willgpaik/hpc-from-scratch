# HPC From Scratch

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24963974.svg)](https://doi.org/10.5281/zenodo.24963974)

Configuration files and command references for [The Login Node](https://theloginnode.com)'s **HPC From Scratch** series. Part 1 builds a six-node home HPC cluster for under $1,300, from choosing the hardware to scheduling GPUs in Slurm.

Each episode has its own directory with the files used in that episode and a short troubleshooting guide. The blog posts cover the "why" and walk through everything step by step. This repo is the source of truth for the files referenced in those posts.

> **Note:** Part 1 (Episodes 1 to 9) is complete. If you are following the Part 1 posts, use the [`part-1`](https://github.com/willgpaik/hpc-from-scratch/tree/part-1) tag. Files on `main` may change as Part 2 adds to the cluster.

## Episodes

### Part 1: The Base Cluster

| Episode | Topic | Blog | Directory |
|---------|-------|------|-----------|
| 1 | Building Real HPC on a Budget | [post](https://theloginnode.com/posts/hpc-from-scratch-01/) | - |
| 2 | RAM, NVMe, and the iGPU Memory Trap | [post](https://theloginnode.com/posts/hpc-from-scratch-02/) | - |
| 3 | The WiFi Login Node | [post](https://theloginnode.com/posts/hpc-from-scratch-03/) | [ep03-network-os/](ep03-network-os/) |
| 4 | NFS, FreeIPA, and Ansible | [post](https://theloginnode.com/posts/hpc-from-scratch-04/) | [ep04-storage-auth/](ep04-storage-auth/) |
| 5 | Slurm Configuration | [post](https://theloginnode.com/posts/hpc-from-scratch-05/) | [ep05-slurm/](ep05-slurm/) |
| 6 | Slurm Accounting, QOS, and Fair Share | [post](https://theloginnode.com/posts/hpc-from-scratch-06/) | [ep06-slurm-accounting/](ep06-slurm-accounting/) |
| 7 | Lmod and Apptainer | [post](https://theloginnode.com/posts/hpc-from-scratch-07/) | [ep07-lmod-apptainer/](ep07-lmod-apptainer/) |
| 8 | MPI and Benchmarks | [post](https://theloginnode.com/posts/hpc-from-scratch-08/) | [ep08-mpi-benchmark/](ep08-mpi-benchmark/) |
| 9 | GPU Scheduling with GRES | [post](https://theloginnode.com/posts/hpc-from-scratch-09/) | [ep09-gpu/](ep09-gpu/) |

### Part 2

In progress. New episodes will be listed here as they are published.

## The Cluster (End of Part 1)

| Hostname | Hardware | Role |
|----------|----------|------|
| `carrier` | Lenovo IdeaPad 1 | Login node (WiFi + Ethernet bridge) |
| `arbiter` | Lenovo ThinkCentre M715q | Management, NFS server |
| `interceptor-01` | Lenovo ThinkCentre M715q | Compute |
| `interceptor-02` | Lenovo ThinkCentre M715q | Compute |
| `observer` | Lenovo ThinkCentre M715q | Visualization |
| `corsair-01` | HP Envy TE01 (GTX 1660 Super) | GPU compute |

All nodes run Rocky Linux 10. The internal cluster subnet is `192.168.50.0/24`, physically isolated from the home network by a Netgear GS308E gigabit switch. The login node bridges WiFi (home network) and Ethernet (cluster).

## Using This Repo

Depending on the episode, a directory contains:

- Configuration file templates (`configs/`)
- Ansible playbooks (`playbooks/`)
- Job scripts and helper scripts (`scripts/`)
- Source code, modulefiles, or examples, where the episode needs them
- A README with a file map and troubleshooting tips

Copy the files to the paths listed in each episode's README, substitute any `<PLACEHOLDERS>`, and follow the blog post for the walkthrough.

To get the files exactly as they were at the end of Part 1:

```bash
git clone --branch part-1 https://github.com/willgpaik/hpc-from-scratch.git
```

## Citation

If you use this work in your research or projects, please cite:

```bibtex
@software{paik2026hpcscratch,
  author    = {Paik, Ghanghoon},
  title     = {HPC From Scratch: Building a Budget HPC Cluster from Consumer Hardware},
  year      = {2026},
  publisher = {Zenodo},
  doi       = {10.5281/zenodo.24963974},
  url       = {https://github.com/willgpaik/hpc-from-scratch}
}
```

To cite the Part 1 snapshot (tag `part-1`), use [10.5281/zenodo.24963975](https://doi.org/10.5281/zenodo.24963975).

## Connect

- Blog: [theloginnode.com](https://theloginnode.com)
- YouTube: [@the_login_node](https://www.youtube.com/@the_login_node)
- LinkedIn: [Ghanghoon Paik](https://www.linkedin.com/in/ghanghoon-paik)
