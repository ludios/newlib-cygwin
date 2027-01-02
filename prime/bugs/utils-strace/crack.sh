# The documented option --crack-error-numbers doesn't exist, and -n has no effect on "windows error N".
strace --crack-error-numbers -o /dev/null true && echo ok || echo "BUG: strace --crack-error-numbers failed, expected the same as strace -n"
strace -n -o /tmp/o cat /nonexistent/x 2> /dev/null
n=$(grep -a -c 'windows error 3' /tmp/o)
[ $n = 0 ] && echo ok || echo "BUG: strace -n left $n times 'windows error 3', expected the text of the error"
