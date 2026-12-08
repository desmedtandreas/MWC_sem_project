#!/bin/bash
while read -r INSTANCE NODES CORES NSTATES; do
    [ -z "$INSTANCE" ] && continue
    sbatch --nodes="$NODES" --ntasks-per-node=1 --cpus-per-task="$CORES" cluster.sh "$INSTANCE" "$NSTATES"
done < configurations.txt
