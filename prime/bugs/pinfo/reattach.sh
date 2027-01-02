strace -o /tmp/st.txt ./reattach > /dev/null
n=$(grep -c "exception c0000008" /tmp/st.txt); rm /tmp/st.txt
if [ "$n" != 0 ]; then echo "BUG"; else echo ok; fi | tr '\n' ' '; echo "$n times an invalid handle was closed, expected 0"
