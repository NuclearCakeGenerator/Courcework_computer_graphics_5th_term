#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
executable="$(realpath "${1:-$root/src/build/research/falling_spheres}")"
output="$(realpath -m "${2:-$root/document/research}")"
mkdir -p "$output"
raw="$(mktemp -d "$output/run-$(date +%Y-%m-%d_%H-%M-%S)-XXXXXX")"

(
    cd "$raw"
    lscpu > environment.txt
    free -h >> environment.txt
    for depth in {0..8}; do
        "$executable" --benchmark --depth "$depth" --warmups 10 --samples 10 --workers 1
    done
)
python3 "$root/src/research/process.py" "$raw" "$output"
