#!/usr/bin/env python3
"""Sample the original x86 map collision functions; requires original_map_oracle."""
from original_map_oracle import Oracle
from pathlib import Path
import struct
import math
from unicorn.x86_const import UC_X86_REG_ESP,UC_X86_REG_ECX,UC_X86_REG_EAX,UC_X86_REG_EIP

def bits(x):return struct.unpack('<I',struct.pack('<f',x))[0]
def call(o,address,this,args):
    sp=0x201ff000;o.uc.mem_write(sp,struct.pack('<'+'I'*(len(args)+1),0x10001000,*[x&0xffffffff for x in args]))
    o.uc.reg_write(UC_X86_REG_ESP,sp);o.uc.reg_write(UC_X86_REG_ECX,this)
    try:o.uc.emu_start(address,0x10001000,count=200000)
    except Exception as error:raise RuntimeError(f'method={address:x} eip={o.uc.reg_read(UC_X86_REG_EIP):x} args={args}') from error
    return o.uc.reg_read(UC_X86_REG_EAX)
def rng(seed):
    seed^=(seed<<13)&0xffffffff;seed^=seed>>17;seed^=(seed<<5)&0xffffffff;return seed&0xffffffff
def samples(world,level,rows):
    seed=12345+world*100+level;offsets=[-13,-.125,0,.125,13,20,39.875]
    for i in range(256):
        r=[]
        for j in range(9):seed=rng(seed);r.append(seed)
        p=[(int(r[0]%8)-1)*40+offsets[r[1]%7],(int(r[2]%12)-2)*25+offsets[r[3]%7],(int(r[4]%(rows+2))-1)*40+offsets[r[5]%7]]
        changes=[(int(r[6]%41)-20)*.125,(int(r[7]%41)-20)*.125,(int(r[8]%41)-20)*.125]
        yield p,changes
def main():
    root=Path(__file__).resolve().parents[3];o=Oracle(root);out=Path('collision81');out.mkdir(exist_ok=True)
    # These primitive conversions have been checked against their original
    # instructions; bypass the CRT CPU-dispatch/import machinery in ceil/ftol.
    def cell(args,size):
        value=o.f(args[0]);lower=len(args)==1 or args[1]!=0
        return (-1 if value<0 else int(value/size) if lower else math.ceil(value/size)-1)&0xffffffff
    o.hooks[0x44b550]=(2,lambda this,a:cell(a,40))
    o.hooks[0x44b5b0]=(2,lambda this,a:cell(a,40))
    o.hooks[0x44b610]=(1,lambda this,a:cell(a,25))
    for world in range(4):
        for level in range(10):
            source=Path('oracle81')/f'{world}_{level}.bin';b=source.read_bytes();rows=struct.unpack_from('<I',b)[0];floor=b[4:4+rows*5]
            m=0x10010000;arr=0x10030000;obj=0x10040000;box=0x10015000;pos=0x10014000;desired=0x10016000
            o.uc.mem_write(m,b'\0'*68);o.uc.mem_write(m+0x10,struct.pack('<III',0,arr,obj));o.uc.mem_write(m+0x28,struct.pack('<II',5,rows));o.uc.mem_write(arr,floor)
            # Keep actual invisible markers from the original resource rows.
            ids=[[284,277,278,279,280,281,282,283,276,265],list(range(285,295)),list(range(300,310)),[595,597,598,599,600,601,602,603,604,575]]
            raw=(root/f'baseline_stage1/assets/maps_candidate/RT_RCDATA_{ids[world][level]}_0409.txt').read_bytes().splitlines();raw=[line for line in raw if line and not line.startswith(b'_')]
            objects=b''.join((line+b'\0'*13)[8:13] for line in reversed(raw));o.uc.mem_write(obj,objects)
            call(o,0x436cc0,box,[0,bits(26),bits(29)])
            result=[]
            methods=[0x44b6e0,0x44ba00,0x44bd30,0x44c060,0x44c100,0x44c370]
            for p,delta in samples(world,level,rows):
                o.uc.mem_write(pos,struct.pack('<fff',*p));call(o,o.symbols['XCollideBox::SetPos'],box,[pos])
                x=int(p[0]/40) if p[0]>=0 else -1;z=int(p[2]/40) if p[2]>=0 else -1
                height=floor[z*5+x]-48 if 0<=x<5 and 0<=z<rows and 48<=floor[z*5+x]<=57 else -1
                for method,axis in zip(methods,[0,2,1,1,0,2]):
                    value=p[axis]+delta[axis];o.uc.mem_write(desired,struct.pack('<f',value))
                    args=[desired,box] if method!=0x44c060 else [desired,pos,pos+8]
                    if method in (0x44c100,0x44c370):args.append(height)
                    hit=call(o,method,m,args);corrected=struct.unpack('<f',o.uc.mem_read(desired,4))[0];result.append((int(hit!=0),corrected))
            with (out/f'{world}_{level}.bin').open('wb') as file:
                for hit,value in result:file.write(struct.pack('<If',hit,value))
            print(world+1,level+1,len(result),flush=True)
if __name__=='__main__':main()
