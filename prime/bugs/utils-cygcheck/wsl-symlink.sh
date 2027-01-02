# cygcheck must follow the symlinks that Cygwin makes by default.
unset CYGWIN; mkdir -p links; ln -sf /bin/ls.exe links/mylink; ls -l links/mylink
links/mylink -d links > /dev/null && echo "links/mylink runs"
for p in links/mylink python3; do
	out=$(cygcheck $p 2>&1); s=$?
	if [[ $s == 0 && $out == *cygwin1.dll* ]]; then echo "ok: cygcheck $p"
	else echo "BUG: cygcheck $p: status $s: $(grep -m1 'could not' <<< "$out")"; fi
done
