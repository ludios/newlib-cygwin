# Misspelled names in getconf's table.
for name in NL_LANGMAX _POSIX2_EXPR_NEST_MAX POSIX2_EXPR_NEST_MAX; do
  v=$(getconf $name 2>&1); s=$?
  if [ $s = 0 ]; then r=ok; else r=BUG; fi
  echo "$r: getconf $name printed '$v' and exited with $s, expected a number and 0"
done
for name in ML_LANGMAX _POSIX2_EXPR_NEXT_MAX POSIX2_EXPR_NEXT_MAX; do
  echo "the wrong name $name: $(getconf $name 2>&1)"
done
