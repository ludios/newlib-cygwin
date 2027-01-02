# If fstab overrides the root directory, cygcheck and strace still look for /usr/bin and /usr/lib in the old one. (After second.sh)
mkdir -p ${r:?}/new/{bin,lib,tmp,etc}; mv $r/bin/{mount,ls,cygcheck,grep}.exe $r/new/bin; cp $r/bin/cyg{pcre2-8-0,intl-8,iconv-2}.dll $r/new/bin
echo "$w/new / ntfs override,binary 0 0" > $r/etc/fstab
{ echo "PATH=/usr/bin:/cygdrive/c${w#C:}/bin"; cat <<'E2'
mount | grep " on /[u ]"
out=$(cygcheck /usr/bin/ls.exe 2>&1) && echo "ok: cygcheck /usr/bin/ls.exe" || echo "BUG: cygcheck /usr/bin/ls.exe prints '${out%$'\n'}', and cygcheck -s:"
cygcheck -s 2>/dev/null | grep -a " /usr/"
E2
} > $r/new/test.sh
run < /dev/null
