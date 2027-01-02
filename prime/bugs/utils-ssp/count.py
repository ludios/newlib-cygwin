# Prints how many calls of the function at the address argv[1] gmon.out has.
import struct, sys
d = open ("gmon.out", "rb").read ()
n = struct.unpack ("<i", d[16:20])[0]
print (sum (c for f, t, c in struct.iter_unpack ("<QQq", d[n:]) if t == int (sys.argv[1], 16)))
