# getconf -a prints "undefined" for confstr() variables, but nothing for others.
n=$(getconf -a | grep -c ' undefined$')
if [ $n = 0 ]; then r=ok; else r=BUG; fi
echo "$r: getconf -a printed the value 'undefined' $n times, expected 0, e.g. '$(getconf -a | grep POSIX_V7_ILP32_OFF32_CFLAGS)', but '$(getconf -a | grep '^ARG_MAX')'"
