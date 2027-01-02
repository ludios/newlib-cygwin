# sort gives up if a line has a byte that is invalid in the charset.
export LC_ALL=en_US.UTF-8
n=$(printf 'Kuchen\nK\xe4se\nBrot\n' | sort 2>/dev/null | wc -l)
if [ "$n" = 3 ]; then echo "ok sort printed all 3 lines"; else echo "BUG sort printed $n lines, expected 3, and this error:"; printf 'Kuchen\nK\xe4se\nBrot\n' | sort; fi
