# ssp drops all arguments of the command, and can't run a POSIX path.
out=$(ssp -d 0x100401000 0x100402000 ./native.exe one two 2>/dev/null)
case $out in
*"arguments: one two"*) echo "ok: the program got its arguments" ;;
*) echo "BUG: the program printed \"$(grep arguments <<< "$out")\", expected \"arguments: one two\"" ;;
esac
out=$(ssp -d 0x100401000 0x100402000 /test/native.exe 2>&1)
case $out in
*"no arguments"*) echo "ok: /test/native.exe ran" ;;
*) echo "BUG: ssp ... /test/native.exe: $(tail -1 <<< "$out")" ;;
esac
