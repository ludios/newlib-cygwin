# cygcheck -i --inst must print each installed package, also if some have capital letters.
# Needs the network (or an /etc/setup/setup.ini that is younger than 3 hours).
d=/etc/setup/installed.db
cp $d /tmp/installed.db.orig
trap 'cp /tmp/installed.db.orig $d' EXIT
# what setup writes after installing these packages
for p in ImageMagick libGL1 libICE6 libSM6 libX11_6 libXext6 libXpm4; do echo "$p $p-1.0-1.tar.bz2 0"; done >> $d
all=$(tail -n +2 $d | cut -d' ' -f1)
n=0 missing=
out=$(cygcheck -i --inst '*' 2>/dev/null | sed -n 's/^Name *: //p')
for p in $all; do
	n=$((n + 1))
	grep -qxF "$p" <<< "$out" || missing+=" $p"
done
if [[ $missing ]]; then
	echo "BUG: cygcheck -i --inst '*' doesn't print $(wc -w <<< "$missing") of $n installed packages:$missing"
else
	echo "ok: cygcheck -i --inst '*' prints all $n installed packages"
fi
