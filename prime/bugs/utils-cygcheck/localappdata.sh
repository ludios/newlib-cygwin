# If it can't write setup.ini anywhere, cygcheck -i must say so. In an ssh session, LOCALAPPDATA is not set.
d=/etc/setup/setup.ini; rm -rf /tmp/si; [[ ! -e $d ]] || mv $d /tmp/si
mkdir $d	# as if the user had no permission to write it
out=$(env -u LOCALAPPDATA cygcheck -i zsh 2>&1); s=$?
rmdir $d; [[ ! -e /tmp/si ]] || mv /tmp/si $d
if [[ $s != 0 && ! $out ]]; then echo "BUG: cygcheck -i zsh prints nothing, not even an error message, status $s"; else echo "ok: status $s: ${out:0:80}"; fi
