# Ctrl+C has no effect on a Cygwin program that strace runs in a terminal.
cat > /tmp/p.py <<"PY"
import pty, os, sys, time, select
pid, fd = pty.fork()
if pid == 0: os.execvp(sys.argv[1], sys.argv[1:])
t = time.time(); sent = False
while time.time() - t < 20:
    if select.select([fd], [], [], 0.2)[0]:
        try: d = os.read(fd, 10000)
        except OSError: break
        if b'\x1b[6n' in d: os.write(fd, b'\x1b[1;1R')
    if not sent and time.time() - t > 4: os.write(fd, b'\x03'); sent = True
    if os.waitpid(pid, os.WNOHANG)[0]: break
t = time.time() - t
print("%s: %s ended after %.1f s, Ctrl+C came after 4 s" % ("BUG" if t > 9 else "ok", " ".join(sys.argv[1:]), t))
PY
python3.12 /tmp/p.py sleep 10
python3.12 /tmp/p.py strace -o /dev/null sleep 10
