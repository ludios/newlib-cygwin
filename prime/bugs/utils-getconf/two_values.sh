# Names that are twice in getconf's table.
for name in _POSIX_SS_REPL_MAX _POSIX_TRACE_EVENT_NAME_MAX _POSIX_TRACE_NAME_MAX _POSIX_TRACE_SYS_MAX _POSIX_TRACE_USER_EVENT_MAX; do
  v=$(getconf $name 2>/dev/null); n=$(getconf $name 2>/dev/null | wc -l)
  if [ $n -le 1 ]; then r=ok; else r=BUG; fi
  echo "$r: getconf $name printed $n lines ($(echo $v)), expected 1"
done
