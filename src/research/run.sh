#!/usr/bin/env bash
set -euo pipefail

if [[ ! -f src/research/Benchmark.cpp ]]; then
    echo "Run this script from the project root." >&2
    exit 1
fi

executable="$(realpath "${1:-src/build/research/falling_spheres}")"
mkdir -p benchmark_raw document/research
shopt -s nullglob
# previous=(benchmark_raw/benchmark-depth-*.csv)
# if (( ${#previous[@]} )); then
#     mkdir -p benchmark_raw/archive
#     archive="$(mktemp -d benchmark_raw/archive/run-XXXXXX)"
#     mv -- "${previous[@]}" "$archive/"
#     if [[ -f benchmark_raw/environment.txt ]]; then
#         mv -- benchmark_raw/environment.txt "$archive/"
#     fi
# fi
lscpu > benchmark_raw/environment.txt
free -h >> benchmark_raw/environment.txt
for depth in {0..8}; do
    "$executable" --benchmark --depth "$depth" --warmups "${WARMUPS:-10}" --samples "${SAMPLES:-10}" --workers "${WORKERS:-1}"
done
python3 src/research/process.py
