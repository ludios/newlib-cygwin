# uids from 2147483648 on, as the users of the first trusted domain have them
# (see "trustPosixOffset" in the user's guide), here with /etc/passwd.
mkpasswd -c | awk -F: -v OFS=: '{ $3 = 2147484882; print }' > /etc/passwd
cat > /tmp/uid.sh <<'END'
u=$(id -u); p=$(cat /proc/self/uid); s=$(grep Uid: /proc/self/status | cut -f 2)
[ "$u" = "$p" ] && r=ok || r=BUG
echo "$r: id -u: $u, /proc/self/uid: $p, status: $s, expected the same"
END
# Through cmd, as children of Cygwin processes inherit the uid.
/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w /bin/bash) /tmp/uid.sh"
rm /etc/passwd
