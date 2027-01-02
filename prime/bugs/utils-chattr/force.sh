# The option -f does nothing.
error=$(chattr -f +h /nonexistent 2>&1)
[[ -z $error ]] && result=ok || result=BUG
echo "$result: chattr -f printed \"$error\" (expected: nothing)"
