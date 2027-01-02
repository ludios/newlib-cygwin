# With "db_home: env" in /etc/nsswitch.conf, the home directory is that of the
# environment of cygserver, if that is running (/home/USER, if it runs as SYSTEM).
C=/cygdrive/c/Windows/System32/cmd.exe
cp /etc/nsswitch.conf /tmp/envhome.sav; echo "db_home: env" > /etc/nsswitch.conf
HOME=/servershome $C /c cygserver.exe > /dev/null 2>&1 &
sleep 4
r=$(HOME=/myhome $C /c "getent.exe passwd $USER" | cut -d: -f6)
/usr/sbin/cygserver -S
if [ "$r" = /myhome ]; then echo "ok $r"; else echo "BUG with HOME=/myhome and \"db_home: env\", the home directory is $r, expected /myhome"; fi
cp /tmp/envhome.sav /etc/nsswitch.conf; rm /tmp/envhome.sav
