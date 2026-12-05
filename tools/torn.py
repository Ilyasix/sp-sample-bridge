"""Preserve two captured journal records. Interrupt the next after five doublewords."""
from analyze import decode_image
from collections import defaultdict
from pathlib import Path
import binascii
import struct
import sys

def make_record(addr,kind,data):
    b=struct.pack('>BHB',len(data),addr,kind)+data
    return ':'+(b+bytes([-sum(b)&255])).hex().upper()+'\n'

def make(source,base,dest):
    rows=defaultdict(dict)
    for line in source.read_text().splitlines():
        if line.startswith('WORD '):
            i,j,value=map(int,line.split()[1:])
            rows[i][j]=value
    records=decode_image(rows)
    assert set(records)=={0,1}
    raw=bytearray(base.read_bytes())
    assert len(raw)==32768 and raw[-2048:]==b'\xff'*2048
    raw[-2048:-1920]=records[0]+records[1]
    third=bytearray(records[1])
    struct.pack_into('<I',third,4,3)
    struct.pack_into('<I',third,60,binascii.crc_hqx(third[:60],0xffff))
    raw[-1920:-1880]=third[:40]
    dest.write_text(make_record(0,4,b'\x08\x00')+
        ''.join(make_record(i,0,raw[i:i+16]) for i in range(0,len(raw),16))+make_record(0,1,b''))
    print('Preserved records 0 and 1, record 2 written through byte 39, no seal, no CRC.')
if __name__=='__main__':make(*map(Path,sys.argv[1:]))
