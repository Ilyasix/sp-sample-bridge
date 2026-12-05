"""UART receiver and deterministic test stimuli. Pass scenario, MCU duration (ms), output directory."""
import binascii
import json
import socket
import struct
import sys
import time
from pathlib import Path

def checksum(row):
    seq, stamp, mg, mark = row[:4]
    return binascii.crc_hqx(struct.pack('<IIhB', seq, stamp, mg, mark), 0xffff)

def collect(s, case, duration, dest):
    current = tick = 0
    begin = None
    finishing = False
    last = time.monotonic()
    s.settimeout(30)
    with (dest/'uart.raw').open('wb', buffering=0) as rx, (dest/'commands.jsonl').open('w', buffering=1) as tx:
        def send(cmd):
            print(json.dumps([current, cmd]), file=tx)
            s.sendall((cmd+'\n').encode())
        stream = s.makefile('rb')
        while True:
            line = stream.readline()
            if not line:
                raise EOFError('serial link closed')
            rx.write(line)
            parts = line.decode('ascii').split()
            if not parts: continue
            kind = parts[0]
            if kind=='D':
                row=list(map(int,parts[1:]))
                seq, stamp, mg, flag, crc, attempt, sent = row
                current=sent
                if checksum(row)!=crc: continue
                if case in ('S3','hold'):
                    if seq%19 in (1,2,3): continue
                    if seq%11==0 and attempt<3: continue
                    if seq%7==0 and attempt<2: continue
                if case=='edge':
                    if seq<3: continue
                    if seq==3 and attempt==1:
                        send('ACK 3\nACK 2\nACK 1\nACK 1\nACK 777777')
                        continue
                    if seq==6 and attempt==1: send('PAUSE\nSTATUS\nBAD')
                    if seq==6 or (seq in (4,5) and attempt<seq-2):continue
                    if 1800<=stamp<4600: continue
                if case in ('S3','hold') and attempt==1 and seq%13==0:send('ACK %d'%seq)
                send('ACK %d'%seq)
            elif kind=='H' and not finishing:
                current=int(parts[1])
                if begin is None:begin=current
                if current-begin>=duration:
                    send('STATS')
                    finishing=True
                    continue
                sec=current//1000
                if sec<tick:continue
                tick=sec+1
                if case in ('S3','hold') and 1<=sec<=40:
                    send('DUMP\nSTATUS'+ ('\nSAVE' if sec%4==1 else ''))
                if case=='edge':
                    if sec==1:send('ACK 6\nRESUME')
                    if sec in (2,3):send('SAVE')
                    if sec==4:send('IMAGE')
                if case=='merge' and sec%5 in (0,3):
                    send('PAUSE' if sec%5==0 else 'RESUME')
                if case=='fault' and sec in (0,5,6):send('STATUS')
                if case=='reset' and sec==1:send('DUMP\nSAVE\nDUMP')
                if case in ('S2','rehearsal') and sec%300==120:send('SAVE\nSTATUS')
                if case in ('sweep','flood') and 1<=sec<=36:
                    prefix='DUMP\n' if case=='flood' else ''
                    send(prefix+'STATUS\n'*[1,4,8,16,40,80][(sec-1)//6]+'BAD')
            elif kind=='LOAD' and finishing:
                if case not in ('S2','rehearsal'):return
                send('IMAGE')
            elif kind=='END' and finishing:
                return
            if time.monotonic()-last>30:
                print('MCU ms',current, flush=True)
                last=time.monotonic()

if __name__=='__main__':
    case, duration, out=sys.argv[1:]
    dest=Path(out)
    dest.mkdir(parents=True,exist_ok=True)
    with socket.create_connection(('127.0.0.1',47731),timeout=5) as link:
        collect(link,case,int(duration),dest)
