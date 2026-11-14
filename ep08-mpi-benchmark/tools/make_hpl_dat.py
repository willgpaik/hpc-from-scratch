#!/usr/bin/env python3
"""Generate an HPL.dat for a given cluster.

Takes the three things that actually decide HPL performance, works out N and
the process grid, and writes a complete input file. Standard library only, so
it runs anywhere Python 3 does.

    python3 make_hpl_dat.py --nodes 2 --cores-per-node 4 --mem-per-node 16

Pass PHYSICAL cores, not the logical CPU count. On a node with SMT, `nproc`
reports twice the number you want, and sizing the process grid off that is the
single most common way to lose half of HPL's throughput.
"""

import argparse
import math
import sys

TEMPLATE = """HPLinpack benchmark input file
Innovative Computing Laboratory, University of Tennessee
HPL.out      output file name (if any)
6            device out (6=stdout,7=stderr,file)
1            # of problems sizes (N)
{n:<13}Ns
1            # of NBs
{nb:<13}NBs
0            PMAP process mapping (0=Row-,1=Column-major)
1            # of process grids (P x Q)
{p:<13}Ps
{q:<13}Qs
16.0         threshold
1            # of panel fact
2            PFACTs (0=left, 1=Crout, 2=Right)
1            # of recursive stopping criterium
4            NBMINs (>= 1)
1            # of panels in recursion
2            NDIVs
1            # of recursive panel fact.
1            RFACTs (0=left, 1=Crout, 2=Right)
1            # of broadcast
1            BCASTs (0=1rg,1=1rM,2=2rg,3=2rM,4=Lng,5=LnM)
1            # of lookahead depth
1            DEPTHs (>=0)
2            SWAP (0=bin-exch,1=long,2=mix)
64           swapping threshold
0            L1 in (0=transposed,1=no-transposed) form
0            U  in (0=transposed,1=no-transposed) form
1            Equilibration (0=no,1=yes)
8            memory alignment in double (> 0)
"""

GIB = 1 << 30


def process_grid(ranks):
    """The factor pair of `ranks` closest to square, with P <= Q.

    HPL wants P <= Q, and a grid close to square keeps the panel broadcasts
    and row swaps balanced. A rank count with no good factorization (a prime)
    falls back to 1 x N, which performs badly.
    """
    p = 1
    for candidate in range(1, int(math.isqrt(ranks)) + 1):
        if ranks % candidate == 0:
            p = candidate
    return p, ranks // p


def main():
    ap = argparse.ArgumentParser(
        description="Generate an HPL.dat sized for your cluster",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__.split("\n", 2)[2])
    ap.add_argument("--nodes", type=int, required=True,
                    help="number of compute nodes")
    ap.add_argument("--cores-per-node", type=int, required=True,
                    help="PHYSICAL cores per node, not logical CPUs")
    ap.add_argument("--mem-per-node", type=float, required=True,
                    help="RAM per node in GiB, as `free -g` reports it")
    ap.add_argument("--nb", type=int, default=192,
                    help="block size (default 192, sane for x86 with "
                         "OpenBLAS; try 256 on larger caches)")
    ap.add_argument("--fraction", type=float, default=0.8,
                    help="fraction of total RAM the matrix should occupy "
                         "(default 0.8)")
    ap.add_argument("--ranks", type=int, default=None,
                    help="override the rank count (default: nodes x cores)")
    ap.add_argument("--expect-gflops", type=float, default=None,
                    help="rough sustained GFLOPS, to estimate the runtime "
                         "for your job's time limit")
    ap.add_argument("-o", "--out", default=None,
                    help="write to this file instead of stdout")
    args = ap.parse_args()

    for name, value in (("--nodes", args.nodes),
                        ("--cores-per-node", args.cores_per_node),
                        ("--nb", args.nb)):
        if value < 1:
            sys.exit("error: %s must be at least 1" % name)
    if not 0 < args.fraction < 1:
        sys.exit("error: --fraction must be between 0 and 1")
    if args.mem_per_node <= 0:
        sys.exit("error: --mem-per-node must be positive")

    ranks = args.ranks if args.ranks else args.nodes * args.cores_per_node
    if ranks < 1:
        sys.exit("error: rank count must be at least 1")
    p, q = process_grid(ranks)

    total_bytes = args.nodes * args.mem_per_node * GIB
    n_raw = math.sqrt(total_bytes * args.fraction / 8)
    n = int(n_raw // args.nb) * args.nb
    if n < args.nb:
        sys.exit("error: not enough memory for even one block of NB=%d" % args.nb)

    matrix_bytes = n * n * 8.0
    per_node = matrix_bytes / args.nodes
    headroom = args.mem_per_node * GIB - per_node

    notes = []
    notes.append("nodes           %d" % args.nodes)
    notes.append("physical cores  %d per node, %d total"
                 % (args.cores_per_node, args.nodes * args.cores_per_node))
    notes.append("ranks           %d  ->  P=%d, Q=%d" % (ranks, p, q))
    notes.append("N               %d  (%d x NB)" % (n, n // args.nb))
    notes.append("NB              %d" % args.nb)
    notes.append("matrix          %.2f GiB total, %.2f GiB per node"
                 % (matrix_bytes / GIB, per_node / GIB))
    notes.append("headroom        %.2f GiB per node for the OS and everything else"
                 % (headroom / GIB))

    flops = (2.0 / 3.0) * n ** 3 + 2.0 * n ** 2
    notes.append("work            %.3e FLOP" % flops)
    if args.expect_gflops:
        seconds = flops / (args.expect_gflops * 1e9)
        notes.append("est. runtime    %.0f s (%.1f min) at %.0f GFLOPS"
                     % (seconds, seconds / 60.0, args.expect_gflops))

    warnings = []
    if ranks != args.nodes * args.cores_per_node:
        warnings.append("rank count was overridden, so it no longer matches "
                        "the physical core count")
    if p == 1 and ranks > 2:
        warnings.append("%d ranks has no good factorization, so the grid is "
                        "1 x %d. HPL performs poorly on a single process row. "
                        "Use a rank count with a factor near its square root."
                        % (ranks, q))
    if headroom < 2 * GIB:
        warnings.append("under 2 GiB of headroom per node. If the node starts "
                        "swapping you are benchmarking your SSD. Lower "
                        "--fraction until this is comfortable.")
    if args.fraction > 0.85:
        warnings.append("--fraction above 0.85 leaves very little for the OS "
                        "and the MPI buffers.")

    text = TEMPLATE.format(n=n, nb=args.nb, p=p, q=q)

    if args.out:
        with open(args.out, "w") as fh:
            fh.write(text)
        print("wrote %s\n" % args.out, file=sys.stderr)
    else:
        sys.stdout.write(text)

    print("\n".join(notes), file=sys.stderr)
    for w in warnings:
        print("\nwarning: %s" % w, file=sys.stderr)

    print("\nRun it with one rank per physical core:", file=sys.stderr)
    print("  #SBATCH -N %d" % args.nodes, file=sys.stderr)
    print("  #SBATCH --ntasks-per-node=%d"
          % (ranks // args.nodes if args.nodes else ranks), file=sys.stderr)
    print("  #SBATCH --hint=nomultithread", file=sys.stderr)
    print("  export OMP_NUM_THREADS=1", file=sys.stderr)
    print("  export OPENBLAS_NUM_THREADS=1", file=sys.stderr)


if __name__ == "__main__":
    main()
