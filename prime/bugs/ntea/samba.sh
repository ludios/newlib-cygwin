#!/usr/bin/env bash
# Runs samba.c on a share of a temporary Samba server on aclank, where the VM runs.
# The server only listens on 127.0.0.1:14445. Start this on Linux, as ntea/samba.sh.
cd "$(dirname "$(readlink -f "$0")")"
ssh aclank bash -s <<'S'
D=/tmp/ntea-smb; rm -rf $D; mkdir -p $D/{p,share}; cd $D
printf '[global]\n interfaces = 127.0.0.1\n bind interfaces only = yes\n smb ports = 14445\n private dir = %s/p\n lock directory = %s/p\n state directory = %s/p\n cache directory = %s/p\n pid directory = %s/p\n ncalrpc dir = %s/p/n\n log file = %s/p/log\n disable spoolss = yes\n load printers = no\n[xa]\n path = %s/share\n read only = no\n' $D $D $D $D $D $D $D $D > smb.conf
printf 'nteatest\nnteatest\n' | pdbedit -s $D/smb.conf -a -u $(whoami) -t > /dev/null 2>&1
setsid nohup timeout 300 smbd -F --no-process-group -s $D/smb.conf > $D/p/out 2>&1 < /dev/null &
sleep 2
S
net=/cygdrive/c/Windows/System32/net.exe
../run -c "$net use '\\\\10.0.2.2\\xa' nteatest /user:$(ssh -n aclank whoami) /tcpport:14445 /persistent:no" | grep -v '^$'
../run samba.c //10.0.2.2/xa
../run -c "$net use '\\\\10.0.2.2\\xa' /delete /y" | grep -v '^$'
ssh -n aclank 'kill $(cat /tmp/ntea-smb/p/smbd.pid) && sleep 1 && rm -rf /tmp/ntea-smb'
