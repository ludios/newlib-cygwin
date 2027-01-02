# "db_home: /%H/cygwin", the example of the manual, gives users who have no
# Windows home directory the home //cygwin, which is a server in the network.
cp /etc/nsswitch.conf /tmp/nohome.sav; echo 'db_home: /%H/cygwin' > /etc/nsswitch.conf
r=$(/cygdrive/c/Windows/System32/cmd.exe /c "getent.exe passwd Guest" | cut -d: -f6)
cp /tmp/nohome.sav /etc/nsswitch.conf; rm /tmp/nohome.sav
if [ "$r" = /home/Guest ]; then echo "ok $r"; else echo "BUG the home of Guest is $r, expected /home/Guest"; fi
