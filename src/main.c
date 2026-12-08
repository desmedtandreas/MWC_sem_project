#include <stdio.h>
#include <graph.h>
#include <data.h>
#include <instance.h>
#include <limits.h>
#include <state.h>
#include <minimum_cut.h>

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
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <instance 1-%d> <threads>\n", argv[0], instanceCount);
        return 1;
    }

    int instanceNumber = atoi(argv[1]) - 1;
    int numThreads = atoi(argv[2]);
    if (instanceNumber < 0 || instanceNumber >= instanceCount || numThreads < 1) {
        fprintf(stderr, "Instance must be between 1 and %d, threads at least 1\n", instanceCount);
        return 1;
    }
    int enoughStates = numThreads * 32;

    printf("Data Parallel | Instance %d | a = %d\n", instanceNumber + 1, data[instanceNumber].a);
    printf("Threads: %d\n", numThreads);
    
    // Create a graph instance from the file and parameter
    Instance* instance = createInstance(data[instanceNumber].filename, data[instanceNumber].a);

    // Compute the minimum cut of the graph
    Solution solution = findMinimumCut(instance, numThreads, enoughStates);
        
    // Print the computed solution
    printSolution(solution, instance->n);

    // Free the instance
    free(solution.partition);
    freeInstance(instance);

    return 0;
}