# db_home in /etc/nsswitch.conf has no effect on SYSTEM, unless the process that
# asks runs as SYSTEM.
cp /etc/nsswitch.conf /tmp/syshome.sav; echo 'db_home: /h/%U' > /etc/nsswitch.conf
r=$(/cygdrive/c/Windows/System32/cmd.exe /c "getent.exe passwd SYSTEM" | cut -d: -f6)
cp /tmp/syshome.sav /etc/nsswitch.conf; rm /tmp/syshome.sav
if [ "$r" = /h/SYSTEM ]; then echo "ok $r"; else echo "BUG with \"db_home: /h/%U\", the home of SYSTEM is $r, expected /h/SYSTEM"; fi
