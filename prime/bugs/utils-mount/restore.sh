# The output of mount -m, as the new /etc/fstab, doesn't restore the mounts. (After second.sh)
check () { # DESCRIPTION FSTAB-LINE PATTERN
	echo "$2" > ${r:?}/etc/fstab
	rm -rf $r/old $r/new
	run <<< 'mount > /old; mount -m > /fstab.new'
	cp $r/fstab.new $r/etc/fstab
	out=$(run <<< 'mount > /new' | tail -n 1)
	a=$(grep -m1 " on $3 " $r/old) b=$(grep -m1 " on $3 " $r/new)
	[[ $a == "$b" ]] && echo "ok: $1" || echo "BUG: $1: '$2' gives '${a#*/r.??????}'; mount -m prints '$(head -n 1 $r/fstab.new)'; with that, it is '${b#*/r.??????}' $out"
}
check usertemp "none /tmp usertemp binary,posix=0 0 0" /tmp
check root "$w / ntfs override,binary,noacl 0 0" /
check cygdrive "none /mnt cygdrive binary,posix=1 0 0" /mnt/c
