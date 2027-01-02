# dash matches with fnmatch(), so a case with a long string crashes it.
dash -c 'x=$(head -c 600000 /dev/zero | tr "\0" a); case $x in *b*) exit 1;; *) exit 0;; esac' 2> /dev/null
s=$?
if [ $s = 0 ]; then echo "ok: dash exits with 0"; else echo "BUG: dash exits with $s, expected 0 (139: segmentation fault)"; fi
