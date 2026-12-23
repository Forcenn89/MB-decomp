#!/usr/bin/env python3
"""Execute the original x86 terrain builder with captured rectangle objects.

Requires Python unicorn, the original EXE and its extracted map resources.
No Windows APIs are executed. Allocation and drawing-object methods are stubbed;
the map builder, neighbour decisions and H-cell conversion execute from the EXE.
"""
import argparse
import csv
import math
from pathlib import Path
import struct
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE,UC_HOOK_MEM_INVALID
from unicorn.x86_const import UC_X86_REG_ESP,UC_X86_REG_EIP,UC_X86_REG_ECX,UC_X86_REG_EAX

class Oracle:
    def __init__(self,root):
        self.root=root;self.exe=(root/'baseline_stage1/original/MageBros.exe').read_bytes()
        self.symbols={}
        with (root/'baseline_stage1/symbols/project_functions.csv').open(encoding='utf-8-sig') as file:
            for row in csv.DictReader(file):self.symbols[row['name']]=int(row['va'],16)
        self.uc=Uc(UC_ARCH_X86,UC_MODE_32);u=self.uc
        pe=struct.unpack_from('<I',self.exe,0x3c)[0];optional=pe+24
        size=struct.unpack_from('<I',self.exe,optional+56)[0]
        u.mem_map(0x400000,(size+4095)&~4095);u.mem_write(0x400000,self.exe[:4096])
        sections=struct.unpack_from('<H',self.exe,pe+6)[0];opt_size=struct.unpack_from('<H',self.exe,pe+20)[0]
        for i in range(sections):
            _,_,rva,length,offset=struct.unpack_from('<8sIIII',self.exe,optional+opt_size+i*40)
            if length:u.mem_write(0x400000+rva,self.exe[offset:offset+length])
        u.mem_map(0,4096);u.mem_map(0x10000000,0x100000);u.mem_map(0x20000000,0x200000);u.mem_map(0x30000000,0x2000000)
        self.hooks={};self.lists={};self.rects={};self.next=0x30000000;self.order=[]
        def reg(name,argc,fn):self.hooks[self.symbols[name]]=(argc,fn)
        reg('JObject3DList::JObject3DList',0,self.list_init)
        reg('JObject3DList::Append',1,lambda this,a:self.lists[this].append(a[0]) or this)
        reg('JObject3DList::Count',0,lambda this,a:len(self.lists[this]))
        reg('JObject3DList::GetAt',1,lambda this,a:self.lists[this][a[0]])
        reg('JObject3D_Rect::JObject3D_Rect',3,self.rect_init)
        reg('JObject3D::SetTexture',1,lambda this,a:this)
        reg('JObject3D_Rect::SetUV',5,self.rect_uv)
        reg('JObject3D::Rotate',2,self.rect_rotate)
        reg('JObject3D::Shift',1,self.rect_shift)
        reg('JObject3D::GetVertexCount',0,lambda this,a:4)
        reg('JObject3D::GetIndexCount',0,lambda this,a:6)
        reg('JObject3D::UsePerspective',1,lambda this,a:this)
        self.hooks[0x46bc23]=(-1,self.allocate)
        u.hook_add(UC_HOOK_CODE,self.code)
        u.hook_add(UC_HOOK_MEM_INVALID,lambda u,t,a,s,v,d: (_ for _ in ()).throw(RuntimeError(f'Invalid memory {a:x}, EIP={u.reg_read(UC_X86_REG_EIP):x}')))
    def f(self,v):return struct.unpack('<f',struct.pack('<I',v))[0]
    def list_init(self,this,args):self.lists[this]=[];self.order.append(this);return this
    def allocate(self,this,args):out=self.next;self.next+=0x400;return out
    def rect_init(self,this,args):
        self.uc.mem_write(0x10013000,struct.pack('<IIII',0,self.symbols['JObject3D::Shift'],0,self.symbols['JObject3D::Rotate']))
        self.uc.mem_write(this,struct.pack('<I',0x10013000))
        self.rects[this]={'size':(self.f(args[1]),self.f(args[2])),'uv':(0,1,0,1,0),'rot':[],'pos':[0,0,0]};return this
    def rect_uv(self,this,args):self.rects[this]['uv']=tuple(self.f(v) for v in args);return this
    def rect_rotate(self,this,args):self.rects[this]['rot'].append((args[0],self.f(args[1])));return this
    def rect_shift(self,this,args):self.rects[this]['pos']=struct.unpack('<fff',self.uc.mem_read(args[0],12));return this
    def code(self,u,address,size,data):
        if address==self.symbols['JObject3D::JObject3D'] or address==0x10001000:u.emu_stop();return
        hook=self.hooks.get(address)
        if not hook:return
        argc,fn=hook;sp=u.reg_read(UC_X86_REG_ESP);ret=struct.unpack('<I',u.mem_read(sp,4))[0]
        n=1 if argc<0 else argc;args=struct.unpack('<'+'I'*n,u.mem_read(sp+4,n*4)) if n else ()
        value=fn(u.reg_read(UC_X86_REG_ECX),args)
        u.reg_write(UC_X86_REG_EAX,value or 0);u.reg_write(UC_X86_REG_ESP,sp+4+max(0,argc)*4);u.reg_write(UC_X86_REG_EIP,ret)
    def build(self,world,lines):
        self.lists={};self.rects={};self.order=[];self.next=0x30000000
        rows=len(lines);walls=bytes(line[0] for line in lines);floors=b''.join(line[2:7] for line in lines)
        m=0x10010000;game=0x10011000;app=0x10012000;wall=0x10020000;floor=0x10030000
        self.uc.mem_write(m,b'\0'*68);self.uc.mem_write(game+4,struct.pack('<I',app))
        self.uc.mem_write(m+4,struct.pack('<I',game));self.uc.mem_write(m+0x10,struct.pack('<II',wall,floor))
        self.uc.mem_write(m+0x28,struct.pack('<IIH',5,rows,[0x9c,0xfb,0xfc,0x2b5][world]));self.uc.mem_write(wall,walls);self.uc.mem_write(floor,floors)
        sp=0x201ff000;self.uc.mem_write(sp,struct.pack('<I',0x10001000));self.uc.reg_write(UC_X86_REG_ESP,sp);self.uc.reg_write(UC_X86_REG_ECX,m)
        try:self.uc.emu_start(self.symbols['XMap::_ConstructFloorAndWall'],0x10001000,count=30000000)
        except Exception as error:raise RuntimeError(f'Original EIP={self.uc.reg_read(UC_X86_REG_EIP):x}') from error
        if len(self.order)!=2:raise RuntimeError('Unexpected terrain lists')
        return bytes(self.uc.mem_read(floor,rows*5)),[[self.rects[p] for p in self.lists[key]] for key in self.order]

def vertices(rect):
    sx,sz=rect['size'];u0,u1,v0,v1,inset=rect['uv'];pos=rect['pos']
    for point,uv in zip([[-sx/2,0,sz/2],[sx/2,0,sz/2],[-sx/2,0,-sz/2],[sx/2,0,-sz/2]],[(u0+inset,v0+inset),(u1-inset,v0+inset),(u0+inset,v1-inset),(u1-inset,v1-inset)]):
        for axis,angle in rect['rot']:
            x,y,z=point;c=math.cos(angle);s=math.sin(angle)
            point=([x,y*c-z*s,y*s+z*c] if axis==0 else [x*c+z*s,y,-x*s+z*c] if axis==1 else [x*c-y*s,x*s+y*c,z])
        yield (*[point[i]+pos[i] for i in range(3)],*uv)

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('output',type=Path);args=parser.parse_args()
    root=Path(__file__).resolve().parents[3];oracle=Oracle(root);args.output.mkdir(exist_ok=True,parents=True)
    ids=[[284,277,278,279,280,281,282,283,276,265],list(range(285,295)),list(range(300,310)),[595,597,598,599,600,601,602,603,604,575]]
    for world in range(4):
        for level in range(10):
            source=(root/f'baseline_stage1/assets/maps_candidate/RT_RCDATA_{ids[world][level]}_0409.txt').read_bytes()
            rows=[]
            for line in source.splitlines():
                if not line or line.startswith(b'_'):break
                rows.append(line)
            floors,meshes=oracle.build(world,list(reversed(rows)))
            with (args.output/f'{world}_{level}.bin').open('wb') as out:
                out.write(struct.pack('<I',len(rows)));out.write(floors)
                for rects in meshes:
                    out.write(struct.pack('<I',len(rects)*4))
                    for rect in rects:
                        for vertex in vertices(rect):out.write(struct.pack('<5f',*vertex))
            print(world+1,level+1,len(rows),[len(m) for m in meshes],flush=True)
if __name__=='__main__':main()
