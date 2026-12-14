# Usage: gnuplot -c scripts/plot_results.gp [results_directory]
results_dir = (ARGC >= 1 ? ARG1 : "results")
summary = results_dir . "/summary.csv"

set terminal pngcairo size 1000,650 font "sans,12"
set datafile separator comma
set datafile columnheaders
set encoding utf8
set grid
unset key
set xrange [-0.3:9.3]
set xtics 0,1,9
set yrange [0:*]
set offsets 0,0,graph 0.08,0
set xlabel "Series i (Pmut = 0.0004 * 1.5^i)"

set output results_dir . "/stability.png"
set title "GA stability versus mutation intensity"
set ylabel "Criterion range (cells)"
plot summary using 1:2 with linespoints linewidth 2 pointtype 7 linecolor rgb "#2563eb"

set output results_dir . "/quality.png"
set title "GA quality versus mutation intensity"
set ylabel "Best criterion (cells)"
plot summary using 1:3 with linespoints linewidth 2 pointtype 7 linecolor rgb "#16a34a"

set output results_dir . "/time.png"
set title "Maximum CPU time versus mutation intensity"
set ylabel "Maximum CPU time (seconds)"
plot summary using 1:4 with linespoints linewidth 2 pointtype 7 linecolor rgb "#dc2626"
unset output
