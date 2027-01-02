# Interrupting strace -p kills the traced program, and Ctrl+C doesn't even interrupt it.
sleep 15 & p=$!
strace -p $p -o /dev/null & s=$!
sleep 2; kill -INT $s; wait $s; sleep 1
kill -0 $p 2>/dev/null && echo "ok: the program survived the end of strace -p" || echo "BUG: the program died together with strace -p, expected it to go on"
cat > /tmp/p.py <<"PY"
import pty, os, sys, time, select
pid, fd = pty.fork()
if pid == 0: os.execvp(sys.argv[1], sys.argv[1:])
t = time.time(); sent = False
while time.time() - t < 14:
    if select.select([fd], [], [], 0.2)[0]:
        try: d = os.read(fd, 10000)
        except OSError: break
        if b'\x1b[6n' in d: os.write(fd, b'\x1b[1;1R')
    if not sent and time.time() - t > 4: os.write(fd, b'\x03'); sent = True
    if os.waitpid(pid, os.WNOHANG)[0]: break
t = time.time() - t
print("%s: strace -p ended %.1f s after its start, Ctrl+C came after 4 s" % ("BUG" if t > 11 else "ok", t))
PY
sleep 20 & p=$!
python3.12 /tmp/p.py strace -o /dev/null -p $p
kill $p 2>/dev/null
