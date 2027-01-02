# cygcheck -i --inst must print the version that is installed, also if setup.ini doesn't have that version anymore.
d=/etc/setup/installed.db
cp $d /tmp/installed.db.orig
trap 'cp /tmp/installed.db.orig $d' EXIT
sed -i 's/^grep .*/grep grep-2.0-9.tar.bz2 1/' $d
cygcheck -cd grep
cygcheck -i --inst grep 2>/dev/null | tee /tmp/out | head -12
v=$(sed -n 's/^Version *: //p' /tmp/out | head -1) r=$(sed -n 's/^Release *: //p' /tmp/out | head -1)
if [[ $v-$r == 2.0-9 ]]; then
	echo "ok: cygcheck -i --inst prints the installed version 2.0-9"
else
	echo "BUG: cygcheck -i --inst prints $v-$r as the installed version, expected 2.0-9"
fi
