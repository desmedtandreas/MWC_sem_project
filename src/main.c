#include <stdio.h>
#include <graph.h>
#include <mpi.h>
#include <omp.h>
#include <data.h>
#include <instance.h>
#include <limits.h>
#include <state.h>
#include <minimum_cut.h>
#include <queue_generator.h>

# define TAG_STATE 0
# define TAG_BEST_SOLUTION 1
# define TAG_RESULT 2
# define TAG_TERMINATE 3

int main(int argc, char* argv[]) {
    // Datasets with the filename and parameter a
    Data data[] = {
        {"graphdata/graf_10_5.txt", 5},
        {"graphdata/graf_10_6b.txt", 5},
        {"graphdata/graf_10_7.txt", 5},
        {"graphdata/graf_15_14.txt", 5},
        {"graphdata/graf_20_7.txt", 7},
        {"graphdata/graf_20_7.txt", 10},
        {"graphdata/graf_20_12.txt", 10},
        {"graphdata/graf_20_17.txt", 10},
        {"graphdata/graf_30_10.txt", 10},
        {"graphdata/graf_30_10.txt", 15},
        {"graphdata/graf_30_20.txt", 15},
        {"graphdata/graf_32_22.txt", 10},
        {"graphdata/graf_32_25.txt", 12},
        {"graphdata/graf_35_25.txt", 12},
        {"graphdata/graf_35_25.txt", 17},
        {"graphdata/graf_40_8.txt", 15},
        {"graphdata/graf_40_8.txt", 20},
        {"graphdata/graf_40_15.txt", 15},
        {"graphdata/graf_40_15.txt", 20},
        {"graphdata/graf_40_25.txt", 20},
    };

    // Looping through the entries in the dataset
    int instanceCount = sizeof(data) / sizeof(data[0]);
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <instance 1-%d> <states> <threads>\n", argv[0], instanceCount);
        return 1;
    }

    int instanceNumber = atoi(argv[1]) - 1;
    int numberOfStates = atoi(argv[2]);
    int numThreads = atoi(argv[3]);
    if (instanceNumber < 0 || instanceNumber >= instanceCount || numberOfStates < 1 || numThreads < 1) {
        fprintf(stderr, "Instance must be between 1 and %d, states and threads at least 1\n", instanceCount);
        return 1;
    }

    int bestSolution = INT_MAX;
    int result;
    int rank, processes;
    double start, end;
    MPI_Status status;
    State state;
    int totalSize = sizeof(State);

    // Create a graph instance from the file and parameter
    Instance* instance = createInstance(data[instanceNumber].filename, data[instanceNumber].a);
    if (instance->n > MAX_INSTANCE_SIZE) {
        fprintf(stderr, "Instance has %d vertices, at most %d are supported\n", instance->n, MAX_INSTANCE_SIZE);
        freeInstance(instance);
        return 1;
    }

    MPI_Init(&argc, &argv);
    start = MPI_Wtime();

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &processes);

    if (rank == 0) {
        printf("Loaded graph: %s\n", data[instanceNumber].filename);
        printf("Number of vertices: %d\n", instance->n);
        printf("Parameter a: %d\n", data[instanceNumber].a);
        printf("Number of threads: %d\n", numThreads);
        printf("Number of processes: %d\n", processes);
        
        int numSlaves = processes - 1;
        int taskInProgress = 0;
        int slave;

        StateArray startingStates = bfs_initialstates(instance->n, instance->a, instance->graph, numberOfStates);

        if (numSlaves == 0) {
            while (startingStates.count > 0) {
                state = startingStates.states[startingStates.count - 1];
                result = findMinimumCut(instance, state, bestSolution, numThreads);
                if (result < bestSolution) {
                    bestSolution = result;
                }
                startingStates.count--;
            }
        }

        for (slave = 1; slave <= numSlaves && startingStates.count > 0; slave++) {
            state = startingStates.states[startingStates.count - 1];

            MPI_Send(&state, totalSize, MPI_BYTE, slave, TAG_STATE, MPI_COMM_WORLD);
            MPI_Send(&bestSolution, 1, MPI_INT, slave, TAG_BEST_SOLUTION, MPI_COMM_WORLD);

            startingStates.count--;
            taskInProgress++;
        }

        while (taskInProgress > 0) {
            MPI_Recv(&result, 1, MPI_INT, MPI_ANY_SOURCE, TAG_RESULT, MPI_COMM_WORLD, &status);
            taskInProgress--;
            if (result < bestSolution) {
                bestSolution = result;
            }

            if (startingStates.count > 0) {
                slave = status.MPI_SOURCE;
                state = startingStates.states[startingStates.count - 1];

                MPI_Send(&state, totalSize, MPI_BYTE, slave, TAG_STATE, MPI_COMM_WORLD);
                MPI_Send(&bestSolution, 1, MPI_INT, slave, TAG_BEST_SOLUTION, MPI_COMM_WORLD);

                startingStates.count--;
                taskInProgress++;
            }
        }

        for (slave = 1; slave <= numSlaves; slave++) {
            MPI_Send(NULL, 0, MPI_BYTE, slave, TAG_TERMINATE, MPI_COMM_WORLD);
        }

        free(startingStates.states);
    }
    else {
        int end = 0;

        while(!end) {
            MPI_Recv(&state, totalSize, MPI_BYTE, 0, MPI_ANY_TAG, MPI_COMM_WORLD, &status);
            if (status.MPI_TAG == TAG_TERMINATE) {
                end = 1;
            } else if (status.MPI_TAG == TAG_STATE) {
                MPI_Recv(&bestSolution, 1, MPI_INT, 0, TAG_BEST_SOLUTION, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                result = findMinimumCut(instance, state, bestSolution, numThreads);

                MPI_Send(&result, 1, MPI_INT, 0, TAG_RESULT, MPI_COMM_WORLD);
            }
        }
    }

    end = MPI_Wtime();

    // Free the instance
    freeInstance(instance);
    MPI_Finalize();

    if (rank == 0) {
        printf("**************************************************\n");
        printf("Minimum cut: %d\n", bestSolution);
        printf("Time taken: %f\n", end - start);
        printf("**************************************************\n");
    }

    return 0;
}