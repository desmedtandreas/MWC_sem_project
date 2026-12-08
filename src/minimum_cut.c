#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <omp.h>
#include <math.h>

#include "state.h"
#include "graph.h"
#include "instance.h"
#include "minimum_cut.h"

#define MAX_QUEUE_SIZE 1000000

int getWeightChange(const int *partition, int idx, int **graph) {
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

int computeLowerBound(int idx, int n, const int *partition, int **graph) {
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

static int getBestWeight(const State *bestState) {
    int weight;
    #pragma omp atomic read
    weight = bestState->weight;
    return weight;
}

void bb_dfs(int n, int a, int **graph, State *state, State *bestState, unsigned long long *recCalls) {
    (*recCalls)++;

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

    if (cX + 1 <= n - a) {
        state->partition[idx] = 0;
        int newWeightX = weight + getWeightChange(state->partition, idx, graph);
        if (newWeightX < getBestWeight(bestState)) {
            int lowerBound = newWeightX + computeLowerBound(idx + 1, n, state->partition, graph);
            if (lowerBound < getBestWeight(bestState)) {
                state->depth = idx + 1;
                state->cX = cX + 1;
                state->weight = newWeightX;
                bb_dfs(n, a, graph, state, bestState, recCalls);
                state->depth = idx;
                state->cX = cX;
                state->weight = weight;
            }
        }
    }

    if (cY + 1 <= a) {
        state->partition[idx] = 1;
        int newWeightY = weight + getWeightChange(state->partition, idx, graph);
        if (newWeightY < getBestWeight(bestState)) {
            int lowerBound = newWeightY + computeLowerBound(idx + 1, n, state->partition, graph);
            if (lowerBound < getBestWeight(bestState)) {
                state->depth = idx + 1;
                state->cY = cY + 1;
                state->weight = newWeightY;
                bb_dfs(n, a, graph, state, bestState, recCalls);
                state->depth = idx;
                state->cY = cY;
                state->weight = weight;
            }
        }
    }

    state->partition[idx] = saved;
}

StateArray bfs_initialstates(int n, int a, int **graph, int enoughStates) {
    State **queue = (State **)malloc(MAX_QUEUE_SIZE * sizeof(State *));
    int front = 0, rear = 0;

    queue[rear++] = initialState(n);

    while (front < rear) {
        int levelSize = rear - front;

        if (levelSize >= enoughStates || queue[front]->depth == n || rear + 2 * levelSize > MAX_QUEUE_SIZE) {
            State **states = (State **)malloc(levelSize * sizeof(State *));
            memcpy(states, &queue[front], levelSize * sizeof(State *));
            free(queue);
            StateArray result = { states, levelSize };
            return result;
        }

        for (int i = 0; i < levelSize; i++) {
            State *current = queue[front++];
            int idx = current->depth;

            if (current->cX + 1 <= n - a) {
                current->partition[idx] = 0;
                int newWeightX = current->weight + getWeightChange(current->partition, idx, graph);
                State *newStateX = newState(n, current->partition, idx + 1, current->cX + 1, current->cY, newWeightX);
                queue[rear++] = newStateX;
            }

            if (current->cY + 1 <= a) {
                current->partition[idx] = 1;
                int newWeightY = current->weight + getWeightChange(current->partition, idx, graph);
                State *newStateY = newState(n, current->partition, idx + 1, current->cX, current->cY + 1, newWeightY);
                queue[rear++] = newStateY;
            }

            freeState(current);
        }
    }

    free(queue);
    StateArray result = { NULL, 0 };
    return result;
}

Solution findMinimumCut(Instance *instance, int numThreads, int enoughStates) {
    int n = instance->n;
    int a = instance->a;
    int **graph = instance->graph;

    State *bestState = initialBestState(n);
    unsigned long long recCalls = 0;
    double start_time = omp_get_wtime();

    StateArray initialStates = bfs_initialstates(n, a, graph, enoughStates);

    #pragma omp parallel for num_threads(numThreads) schedule(dynamic) reduction(+:recCalls)
    for (int i = 0; i < initialStates.count; i++) {
        bb_dfs(n, a, graph, initialStates.states[i], bestState, &recCalls);
    }

    double end_time = omp_get_wtime();
    double time_taken = end_time - start_time;

    for (int i = 0; i < initialStates.count; i++) {
        freeState(initialStates.states[i]);
    }
    free(initialStates.states);

    Solution solution;
    solution.partition = bestState->partition;
    solution.minWeight = bestState->weight;
    solution.recCalls = recCalls;
    solution.time = time_taken;

    free(bestState);

    return solution;
}

void printSolution(Solution solution, int n) {
    printf("**************************************************\n");
    printf("Minimum cut: %d\n", solution.minWeight);
    printf("Recursive calls: %llu\n", solution.recCalls);
    printf("Time taken: %f\n", solution.time);
    printf("**************************************************\n");
}
