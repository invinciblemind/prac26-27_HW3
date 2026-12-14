#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

usage() {
    printf '%s\n' 'Usage: run_experiments.sh [i] [--output-dir directory] [--ga executable]'
    printf '%s\n' 'Without i, runs series 0..9; each series contains runs 1..10.'
}
fail() { printf 'run_experiments: %s\n' "$*" >&2; exit 1; }

project_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
ga="$project_dir/build/ga"
output_dir="$project_dir/results"
series=''
output_seen=0
ga_seen=0
while (($#)); do
    case "$1" in
        --help) usage; exit 0 ;;
        --output-dir)
            (($# >= 2)) || fail 'Missing --output-dir value'
            ((output_seen == 0)) || fail 'Duplicate --output-dir'
            [[ -n "$2" && "$2" != --* ]] || fail 'Invalid output directory'
            output_dir=$2; output_seen=1; shift 2 ;;
        --ga)
            (($# >= 2)) || fail 'Missing --ga value'
            ((ga_seen == 0)) || fail 'Duplicate --ga'
            [[ -n "$2" && "$2" != --* ]] || fail 'Invalid executable path'
            ga=$2; ga_seen=1; shift 2 ;;
        [0-9])
            [[ -z "$series" ]] || fail 'Only one series may be specified'
            series=$1; shift ;;
        *) fail "Unknown argument: $1" ;;
    esac
done
[[ -x "$ga" ]] || fail "Executable is unavailable: $ga"
mkdir -p -- "$output_dir"
lock_dir="$output_dir/.experiments.lock"
mkdir -- "$lock_dir" 2>/dev/null || fail "Output directory is locked: $lock_dir"
trap 'rm -f -- "$lock_dir/candidate.csv"; rmdir -- "$lock_dir"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

csv="$output_dir/runs.csv"
header='i,run,pmut,seed,cpu_seconds,criterion'
if [[ ! -e "$csv" ]]; then printf '%s\n' "$header" > "$csv"; fi

# Validate both existing protocols and each new row without depending on analyze.
validate_csv() {
    awk -F, '
    function bad(message) { print "run_experiments: " message > "/dev/stderr"; invalid=1; exit 1 }
    function abs(x) { return x < 0 ? -x : x }
    NR == 1 {
        if ($0 != "i,run,pmut,seed,cpu_seconds,criterion") bad("Invalid CSV header")
        next
    }
    {
        number="^[0-9]+([.][0-9]*)?([eE][+-]?[0-9]+)?$"
        if (NF != 6 || $1 !~ /^[0-9]$/ || $2 !~ /^([1-9]|10)$/) bad("Invalid series/run or column count")
        if ($4 !~ /^(0|[1-9][0-9]*)$/ || length($4)>20 || (length($4)==20 && ("x" $4)>"x18446744073709551615")) bad("Invalid seed")
        if ($3 !~ number || $5 !~ number || $6 !~ /^(0|[1-9][0-9]*)$/ || $6+0>2500) bad("Invalid numeric field")
        expected=0.0004 * (1.5 ^ ($1+0))
        p=$3+0; cpu=$5+0
        if (p>1.7976931348623157e308 || cpu>1.7976931348623157e308 || abs(p-expected)>expected*1e-12) bad("Invalid Pmut or CPU time")
        key=$1 SUBSEP $2
        if (seen[key]++) bad("Duplicate series/run pair")
    }
    END {
        if (NR==0) { print "run_experiments: Empty CSV protocol" > "/dev/stderr"; exit 1 }
        if (invalid) exit 1
    }
    ' "$1"
}
validate_csv "$csv" || exit 1
# A valid final row without LF must not be joined to the next appended row.
if [[ -n "$(tail -c 1 "$csv")" ]]; then printf '\n' >> "$csv"; fi

if [[ -n "$series" ]]; then first=$series; last=$series; else first=0; last=9; fi
for ((i=first; i<=last; ++i)); do
    for ((run=1; run<=10; ++run)); do
        initial="$output_dir/series_${i}_run_${run}_sol.txt"
        after="$output_dir/series_${i}_run_${run}_sol_after100.txt"
        if awk -F, -v i="$i" -v r="$run" 'NR>1 && $1==i && $2==r {found=1} END {exit !found}' "$csv"; then
            [[ -f "$initial" && -f "$after" ]] || fail "Recorded run ($i,$run) is missing field files"
            printf 'Skipping completed run (%s,%s)\n' "$i" "$run" >&2
            continue
        fi
        printf 'Running series %s, run %s\n' "$i" "$run" >&2
        if ! row=$("$ga" --series "$i" --run "$run" --output-dir "$output_dir"); then
            fail "Run ($i,$run) failed; successful previous rows were preserved"
        fi
        [[ -n "$row" && "$row" != *$'\n'* ]] || fail "Run ($i,$run) did not return one CSV row"
        [[ "$row" == "$i,$run,"* ]] || fail "Run ($i,$run) returned mismatched identifiers"
        candidate="$lock_dir/candidate.csv"
        printf '%s\n%s\n' "$header" "$row" > "$candidate"
        validate_csv "$candidate" || exit 1
        rm -- "$candidate"
        [[ -f "$initial" && -f "$after" ]] || fail "Run ($i,$run) did not save both fields"
        printf '%s\n' "$row" >> "$csv"
    done
done
printf 'Protocol saved: %s\n' "$csv" >&2
