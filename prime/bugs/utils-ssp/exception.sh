# ssp ends the program at its first exception, even if the program handles it.
# Every Cygwin program raises one while it starts, to name its signal thread.
out=$(ssp -d 0x100401000 0x100402000 "echo hi" 2>/dev/null)
case $out in
*hi*) echo "ok: echo printed hi" ;;
*) echo "BUG: \"echo hi\" printed nothing, expected hi. ssp printed: $(tail -1 <<< "$out")" ;;
esac
out=$(ssp -d 0x100401000 0x100402000 "./native.exe exception" 2>/dev/null)
case $out in
*"went on"*) echo "ok: the program went on after an exception that it handles" ;;
*) echo "BUG: the program was ended at an exception that it handles" ;;
esac
