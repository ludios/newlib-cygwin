# The program doesn't get the variables of the environment.
export SSPTEST=1
echo "without ssp: $(./native.exe env)"
out=$(ssp -d 0x100401000 0x100402000 "./native.exe env" 2>/dev/null)
case $out in
*"is set"*) echo "ok: SSPTEST is set" ;;
*) echo "BUG: with ssp: $(grep SSPTEST <<< "$out"), expected: SSPTEST is set" ;;
esac
