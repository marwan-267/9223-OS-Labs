#!/bin/bash
if [ $# -ne 3 ]; then
    echo "Usage: $0 first second"
    exit 1
fi
1st=$1
2nd=$2
3rd=$3
echo "1st" "2nd" "3rd"
