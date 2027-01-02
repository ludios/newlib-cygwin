# After an interrupted download of setup.ini, cygcheck -i must not use the partial file.
d=/etc/setup/setup.ini
[[ ! -e $d ]] || mv $d /tmp/setup.ini.orig
trap 'rm -f $d; [[ ! -e /tmp/setup.ini.orig ]] || mv /tmp/setup.ini.orig $d' EXIT
cygcheck -i --curr zsh &
pid=$!
# wait until the download has begun, then interrupt it, like Ctrl+C
for ((i = 0; i < 1000; i++)); do [[ -s $d ]] && break; sleep 0.01; done
kill $pid; wait $pid 2>/dev/null
echo; ls -l $d
out=$(cygcheck -i --curr zsh 2>&1); status=$?
echo "second run: status $status, output: '${out:0:60}'"
if [[ $out == *Version* ]]; then
	echo "ok: the next cygcheck -i zsh prints the package"
else
	echo "BUG: after an interrupted download, cygcheck -i zsh prints nothing, and its status is $status"
fi
