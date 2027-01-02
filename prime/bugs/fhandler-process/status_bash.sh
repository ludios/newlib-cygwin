# bash reads /proc/PID/status of a program with a long name, then can't fork.
for name in short_name program_with_a_name_of_47_characters_0123456789; do
  cp /bin/sleep.exe /tmp/$name.exe
  bash -c '
    "$1" 30 &
    sleep 1
    while read a b; do :; done < /proc/$!/status
    /bin/echo "$1: bash can still fork"
    kill $!
  ' x /tmp/$name 2>&1 | head -n 3 | cut -c 1-150
done
