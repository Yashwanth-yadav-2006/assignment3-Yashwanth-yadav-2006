#!/bin/sh

if [ $# -ne 2 ]; then
    echo "Error: Please provide directory and search string"
    exit 1
fi

filesdir=$1
searchstr=$2

if [ ! -d "$filesdir" ]; then
    echo "Error: Directory does not exist"
    exit 1
fi

num_files=$(find "$filesdir" -type f | wc -l)

num_matching_lines=$(grep -r -h -c "$searchstr" "$filesdir" 2>/dev/null | awk '{sum += $1} END {print sum+0}')

echo "The number of files are $num_files and the number of matching lines are $num_matching_lines"
