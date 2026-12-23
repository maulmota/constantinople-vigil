#!/bin/bash
# all.sh fighter : faults of every clip, four processes
P=F:/constantinople/.venv/Scripts/python.exe
for i in 0 1 2 3; do $P -B Checks/strip.py $1 all $i/4 > Checks/all_$1_$i.txt 2>&1 & done; wait
cat Checks/all_$1_?.txt | grep -v "arms ok" ; echo "$(cat Checks/all_$1_?.txt | grep -c 'arms ok') clean"
