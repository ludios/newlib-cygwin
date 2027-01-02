# cygcheck python3.12 must find python3.12.exe.
python3.12 -c 'print ("python3.12 runs")'
out=$(cygcheck python3.12 2>&1); s=$?
if [[ $s == 0 ]]; then echo "ok: cygcheck python3.12"; else echo "BUG: cygcheck python3.12: status $s: $(head -1 <<< "$out")"; fi
