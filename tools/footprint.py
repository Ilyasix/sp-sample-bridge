"""Attribute live map input sections and count application code, excluding libraries."""
from collections import defaultdict
from pathlib import Path
import json,re,subprocess,sys

def measure(path,revision):
    body=path.read_text().split('Linker script and memory map')[-1].split('Cross Reference Table')[0]
    totals=defaultdict(lambda:dict(flash=0,ram=0))
    symbols={}
    for match in re.finditer(r'^\s+\.(\S+)\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+) build/(\S+\.o)\s*$',body,re.M):
        name,addr,size,obj=match.groups()
        start=int(addr,16)
        n=int(size,16)
        if not n:continue
        if 0x8000000<=start<0x8008000 or name.startswith('data'):
            totals[obj]['flash']+=n
        if 0x20000000<=start<0x20003000:
            totals[obj]['ram']+=n
        if n>=60:symbols[name]=[obj,n]
    def git(*args):
        return subprocess.check_output(['git',*args]).decode()
    code={}
    for name in git('ls-tree','-r','--name-only',revision,'firmware/App','firmware/Platform','firmware/Devices').splitlines():
        if not name.endswith(('.c','.h')):continue
        text=git('show',revision+':'+name)
        code[name]=sum(bool(line.strip()) for line in re.sub(r'/\*.*?\*/|//[^\n]*','',text,flags=re.S).splitlines())
    section={k:int(v,16) for k,v in re.findall(r'^\.(\S+)\s+0x[\da-f]+\s+0x([0-9a-f]+)',body,re.M)}
    return dict(revision=revision,objects=totals,large=symbols,lines=code,sloc=sum(code.values()),sections=section)

if __name__=='__main__':
    print(json.dumps(measure(Path(sys.argv[1]),sys.argv[2]),indent=1))
