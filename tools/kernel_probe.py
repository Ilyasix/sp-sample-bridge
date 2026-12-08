"""Read a single isolated DIAG run and drive UART wake-up with one line per READY."""
import sys
import socket
from pathlib import Path

def collect(s,case,duration,dest):
    s.settimeout(10)
    with s.makefile('rb') as inp, (dest/'uart.raw').open('wb',buffering=0) as out, (dest/'ping.raw').open('wb') as tx:
        for line in inp:
            out.write(line)
            if line.startswith(b'READY '):
                s.sendall(b'PING\n')
                tx.write(b'PING\n')
            if line.startswith((b'OVERFLOW',b'DONE',b'ASSERT')):return
        raise RuntimeError('truncated output')
if __name__=='__main__':
    with socket.create_connection(('127.0.0.1',47731),timeout=5) as s:
        collect(s,'diag',0,Path(sys.argv[1]))
