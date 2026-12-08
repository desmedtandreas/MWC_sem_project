#include <stdio.h>
#include <stdlib.h>
#include <omp.h>
#include <limits.h>
#include <time.h>
#include <string.h>
#include "state.h"
#include "graph.h"
#include "instance.h"
#include "minimum_cut.h"

#define PARALLEL_THRESHOLD 10

int getWeightChange(int* partition, int idx, int** graph) {
    int weight = 0;
    if (partition[idx] == 1) {
        for (int i = 0; i < idx; i++) {
            if (partition[i] == 0) weight += graph[idx][i];
        }
    } else if (partition[idx] == 0) {
        for (int i = 0; i < idx; i++) {
            if (partition[i] == 1) weight += graph[idx][i];
        }
    }
    return weight;
}

int computeLowerBound(int idx, int n, int *partition, int **graph) {
    int lowerBound = 0;
    for (int i = idx; i < n; i++) {
        int costIfX = 0, costIfY = 0;
        for (int j = 0; j < idx; j++) {
            if (partition[j] == 1)
                costIfX += graph[i][j];
            else if (partition[j] == 0)
                costIfY += graph[i][j];
        }
        lowerBound += (costIfX < costIfY ? costIfX : costIfY);
    }
    return lowerBound;
}

static unsigned long long threadRecCalls = 0;
#pragma omp threadprivate(threadRecCalls)

static int getBestWeight(const State *bestState) {
    int weight;
    #pragma omp atomic read
    weight = bestState->weight;
    return weight;
}

void bb_dfs(int n, int a, int **graph, State *state, State *bestState) {
    threadRecCalls++;

    if (state->depth == n) {
        if (state->weight < getBestWeight(bestState)) {
            #pragma omp critical
            {
                if (state->weight < bestState->weight) {
                    memcpy(bestState->partition, state->partition, n * sizeof(int));
                    bestState->depth = state->depth;
                    bestState->cX = state->cX;
                    bestState->cY = state->cY;
                    #pragma omp atomic write
                    bestState->weight = state->weight;
                }
            }
        }
        return;
    }

    int idx = state->depth;
    int saved = state->partition[idx];
    int weight = state->weight;
    int cX = state->cX;
    int cY = state->cY;

    state->partition[idx] = 0;
    int newWeightX = weight + getWeightChange(state->partition, idx, graph);
    if (cX + 1 <= n - a && newWeightX < getBestWeight(bestState)) {
        int lowerBound = newWeightX + computeLowerBound(idx + 1, n, state->partition, graph);
        if (lowerBound < getBestWeight(bestState)) {
            if (idx < PARALLEL_THRESHOLD) {
                State *newStateX = newState(n, state->partition, idx + 1, cX + 1, cY, newWeightX);
                #pragma omp task firstprivate(newStateX)
                {
                    bb_dfs(n, a, graph, newStateX, bestState);
                    freeState(newStateX);
                }
            } else {
                state->depth = idx + 1;
                state->cX = cX + 1;
                state->weight = newWeightX;
                bb_dfs(n, a, graph, state, bestState);
                state->depth = idx;
                state->cX = cX;
                state->weight = weight;
            }
        }
    }

    state->partition[idx] = 1;
    int newWeightY = weight + getWeightChange(state->partition, idx, graph);
    if (cY + 1 <= a && newWeightY < getBestWeight(bestState)) {
        int lowerBound = newWeightY + computeLowerBound(idx + 1, n, state->partition, graph);
        if (lowerBound < getBestWeight(bestState)) {
            if (idx < PARALLEL_THRESHOLD) {
                State *newStateY = newState(n, state->partition, idx + 1, cX, cY + 1, newWeightY);
                #pragma omp task firstprivate(newStateY)
                {
                    bb_dfs(n, a, graph, newStateY, bestState);
                    freeState(newStateY);
                }
            } else {
                state->depth = idx + 1;
                state->cY = cY + 1;
                state->weight = newWeightY;
                bb_dfs(n, a, graph, state, bestState);
                state->depth = idx;
                state->cY = cY;
                state->weight = weight;
            }
        }
    }

    state->partition[idx] = saved;

    if (idx < PARALLEL_THRESHOLD) {
        #pragma omp taskwait
    }
}

Solution findMinimumCut(Instance *instance, int numThreads) {
    int n = instance->n;
    int a = instance->a;
    int **graph = instance->graph;

    State *state = initialState(n);
    State *bestState = initialBestState(n);

    unsigned long long recCalls = 0;
    double start_time = omp_get_wtime();

    #pragma omp parallel num_threads(numThreads)
    {
        threadRecCalls = 0;
        #pragma omp barrier

        #pragma omp single
        {
            bb_dfs(n, a, graph, state, bestState);
        }

        #pragma omp atomic
        recCalls += threadRecCalls;
    }

    freeState(state);

    double end_time = omp_get_wtime();
    double time_taken = end_time - start_time;

    Solution solution;
    solution.partition = bestState->partition;
    solution.minWeight = bestState->weight;
    solution.recCalls = recCalls;
    solution.time = time_taken;

    free(bestState); // partition is owned by solution now

    return solution;
}

void printSolution(Solution solution, int n) {
    printf("**************************************************\n");
    printf("Minimum cut: %d\n", solution.minWeight);
    printf("Recursive calls: %llu\n", solution.recCalls);
    printf("Time taken: %f\n", solution.time);
    printf("**************************************************\n");
}
