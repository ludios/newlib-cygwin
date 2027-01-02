# A file whose owner and group are the same SID, as with Microsoft accounts.
# Here, a line in /etc/group makes this possible with a local account. Only a
# process without a Cygwin parent looks for that file again, hence cmd.exe.
echo "samesid:$(getent passwd $(id -u) | sed 's/.*\(S-1-5-21[-0-9]*\).*/\1/'):$(id -u):" > /etc/group
cat > /test/samesid.sh <<'END'
mkdir -p /test/samesid.d; cd /test/samesid.d; setfacl -b -k . 2> /dev/null; rm -f samesid.f; touch samesid.f; chgrp $(id -u) samesid.f; chmod 604 samesid.f
stat -c 'uid %u, gid %g, mode %a' samesid.f
getfacl samesid.f > /dev/null && echo "ok: getfacl works" || echo "BUG: getfacl fails (expected: it prints the ACL)"
chmod 640 samesid.f; m=$(stat -c %a samesid.f); [ $m = 640 ] && echo "ok: mode 640" || echo "BUG: after chmod 640, the mode is $m (expected: 640)"
cd ..; rm -rf samesid.d
END
/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w /bin/bash.exe) /test/samesid.sh"
rm -f /etc/group /test/samesid.sh
