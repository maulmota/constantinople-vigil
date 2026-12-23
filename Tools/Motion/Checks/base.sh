P=F:/constantinople/.venv/Scripts/python.exe
run(){ $P -B film.py $1 Checks/Base/$1.jpg $2 --n 7 --views 180,60 --size 260x340 2>&1 | tail -1; }
(run martim "idle run_f heavy"; run toxotes "idle_combat run_f heavy") &
(run kandelaptes "idle_combat run_f heavy"; run varangian "idle_combat run_f axe_1") &
(run spatharios "idle_combat run_f sabre_1"; run melodos "idle_combat run_f mace_1"; run alchemist "idle_combat run_f jet_1") &
wait
