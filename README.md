# Minimum Weighted Cut — NIE-PDP Semestral Project

Semestral project for the course **Parallel and Distributed Programming (NIE-PDP)** at the Faculty of Information Technology, Czech Technical University in Prague (2025).

The project solves the size-constrained minimum weighted cut problem with a branch-and-bound search in C. It has four versions: sequential, OpenMP task parallelism, OpenMP data parallelism, and a distributed MPI + OpenMP version. Each version lives on its own branch.

## Problem

Given an undirected, edge-weighted graph `G = (V, E)` with `n` vertices and an integer `a`, split the vertices into two disjoint sets `X` and `Y` such that

- `|Y| = a` and `|X| = n − a`, and
- the total weight of the edges between `X` and `Y` (the cut) is minimal.

## Algorithm

All versions use the same depth-first branch-and-bound search:

1. Vertices are assigned in order `0, 1, …, n−1`. At depth `d`, vertex `d` goes either to `X` or to `Y`, so each node of the search tree has at most two children.
2. When a vertex is assigned, the cut weight is updated with the edges between that vertex and the already-assigned vertices on the other side.
3. A branch is cut off when
   - the target set is already full (`|X| = n − a` or `|Y| = a`),
   - the current cut weight is not lower than the best solution found so far, or
   - the **lower bound** is not lower than the best solution. The lower bound is the current weight plus, for every unassigned vertex, the cheaper of its two options: the weight of its edges to `X` or to `Y` among the vertices assigned so far.
4. A complete assignment that is cheaper than the best one becomes the new best solution.

## Branches

| Branch | Version | Parallelisation |
|---|---|---|
| `main` | First sequential version (runs the first 10 instances in one go) | — |
| `sequential` | Final sequential version, backtracks in place without copying states | — |
| `task-parallel` | OpenMP task parallelism | The top `PARALLEL_THRESHOLD` levels of the search tree spawn `omp task`s; deeper levels run sequentially inside each task |
| `data-parallel` | OpenMP data parallelism | A breadth-first search expands the tree until there are enough starting states; these are then searched with an `omp parallel for` |
| `mpi` | MPI + OpenMP | Master–slave: the master (rank 0) builds starting states with BFS and hands them out to the slaves one by one; each slave searches its subtree with OpenMP tasks and returns the best cut it found |

## Repository layout

```
├── include/          Header files (graph, instance, state, solver)
├── src/
│   ├── main.c        Instance list and program entry point
│   ├── graph.c       Reading the adjacency matrix from a file
│   ├── instance.c    Problem instance (graph + parameter a)
│   ├── state.c       Search state: partial partition, depth, set sizes, cut weight
│   └── minimum_cut.c Branch-and-bound search
├── graphdata/        Test graphs
├── Makefile
└── cluster.sh        Slurm job script (on the sequential and parallel branches)
```

The `mpi` branch also has `src/queue_generator.c` (BFS that produces the starting states), `cluster_bulk.sh`, `generate_configurations.sh` and `configurations.txt` for submitting a grid of runs.

## Input format

Each file in `graphdata/` holds one graph:

```
n
w(0,0)   w(0,1)   …  w(0,n−1)
…
w(n−1,0) w(n−1,1) …  w(n−1,n−1)
```

The first number is the number of vertices, followed by a symmetric `n × n` adjacency matrix. A `0` means there is no edge. In `graf_N_K.txt`, `N` is the number of vertices and `K` the average vertex degree; edge weights are between 80 and 120.

## Instances

The instances are defined in `src/main.c` and selected by their number on the command line.

| # | File | n | a | Minimum cut |
|---:|---|---:|---:|---:|
| 1 | `graf_10_5.txt` | 10 | 5 | 974 |
| 2 | `graf_10_6b.txt` | 10 | 5 | 1300 |
| 3 | `graf_10_7.txt` | 10 | 5 | 1593 |
| 4 | `graf_15_14.txt` | 15 | 5 | 4963 |
| 5 | `graf_20_7.txt` | 20 | 7 | 2110 |
| 6 | `graf_20_7.txt` | 20 | 10 | 2378 |
| 7 | `graf_20_12.txt` | 20 | 10 | 5060 |
| 8 | `graf_20_17.txt` | 20 | 10 | 7995 |
| 9 | `graf_30_10.txt` | 30 | 10 | 4636 |
| 10 | `graf_30_10.txt` | 30 | 15 | 5333 |
| 11 | `graf_30_20.txt` | 30 | 15 | 13159 |
| 12 | `graf_32_22.txt` | 32 | 10 | 13707 |
| 13 | `graf_32_25.txt` | 32 | 12 | 18114 |
| 14 | `graf_35_25.txt` | 35 | 12 | 18711 |
| 15 | `graf_35_25.txt` | 35 | 17 | 21163 |
| 16 | `graf_40_8.txt` | 40 | 15 | 4256 |
| 17 | `graf_40_8.txt` | 40 | 20 | 4690 |
| 18 | `graf_40_15.txt` | 40 | 15 | 10098 |
| 19 | `graf_40_15.txt` | 40 | 20 | 11361 |
| 20 | `graf_40_25.txt` | 40 | 20 | 21697 |

## Building and running

Check out the branch you want and build it with `make`. The binary is written to `build/`.

```bash
git checkout <branch>
make
```

| Branch | Run | Arguments |
|---|---|---|
| `main` | `./build/program.out` | — (solves instances 1–10) |
| `sequential` | `./build/program.out <instance>` | instance number 1–20 |
| `task-parallel` | `./build/program <instance> <threads>` | instance number, number of OpenMP threads |
| `data-parallel` | `./build/program <instance> <threads>` | instance number, number of OpenMP threads |
| `mpi` | `mpirun -np <processes> ./build/mpi_program <instance> <states> <threads>` | instance number, minimum number of starting states generated by the master, OpenMP threads per process |

The OpenMP branches need a compiler with OpenMP support (`gcc` with `-fopenmp`). The `mpi` branch uses the `cc` compiler wrapper of the HPE Cray Programming Environment; on a machine with Open MPI or MPICH, build it with `make CC=mpicc`.

Every run prints the minimum cut, the number of recursive calls (not on `mpi`) and the wall-clock time of the search.

## Running on the cluster

The `cluster.sh` scripts are Slurm job scripts for the faculty cluster (HPE Cray Programming Environment). The number of threads is taken from `--cpus-per-task`:

```bash
# sequential
sbatch cluster.sh <instance>

# task-parallel / data-parallel
sbatch --cpus-per-task=<threads> cluster.sh <instance>

# mpi: one process per node
sbatch --nodes=<nodes> --ntasks-per-node=1 --cpus-per-task=<threads> cluster.sh <instance> <states>
```

On the `mpi` branch, `./generate_configurations.sh` writes `configurations.txt` (instance, nodes, cores, states per line) and `./cluster_bulk.sh` submits one job per line.

## Results

Wall-clock time in seconds for the harder instances, taken from the Slurm output files (`run_task-*.out`, `run_data-*.out`) on the `task-parallel` and `data-parallel` branches.

**Task parallelism (OpenMP tasks)**

| Instance | 2 threads | 4 threads | 8 threads | 16 threads | 32 threads |
|---:|---:|---:|---:|---:|---:|
| 13 | 89.0 | 61.6 | 32.3 | 19.3 | 10.7 |
| 14 | 304.5 | 250.4 | 129.7 | 69.1 | 35.4 |
| 15 | — | 440.9 | 274.4 | 161.4 | 95.7 |
| 16 | 98.0 | 62.7 | 42.2 | 18.6 | 11.9 |
| 17 | 129.2 | 82.7 | 58.3 | 37.3 | 24.9 |

**Data parallelism (BFS + `omp parallel for`)**

| Instance | 2 threads | 4 threads | 8 threads | 16 threads | 32 threads |
|---:|---:|---:|---:|---:|---:|
| 13 | 89.5 | 57.2 | 33.5 | 19.6 | 14.5 |
| 14 | 310.9 | 188.5 | 138.1 | 96.3 | 72.6 |
| 15 | 599.4 | 318.2 | 180.0 | 102.6 | 69.1 |
| 16 | 116.4 | 76.4 | 43.4 | 38.3 | 23.4 |
| 17 | 158.3 | 75.6 | 46.7 | 31.4 | 18.7 |
