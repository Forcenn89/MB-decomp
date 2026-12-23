#!/usr/bin/env python3
"""Capture spline and dragon routes by executing the original x86 game code.

Requires the optional Python package unicorn. The original EXE supplies spline
math, reference coordinates, route node order, and timing. Only allocation,
position assignment, and deterministic random selection use small stubs.
No Windows APIs or original rendering code are executed.
"""
import argparse, ctypes, hashlib, json, struct
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP,UC_X86_REG_ECX,UC_X86_REG_EIP,UC_X86_REG_EAX

class Oracle:
    def __init__(self, root):
        data=(root / 'baseline_stage1/original/MageBros.exe').read_bytes()
        pe=struct.unpack_from('<I',data,0x3c)[0];opt=pe+24
        size=struct.unpack_from('<I',data,opt+56)[0]
        self.u=Uc(UC_ARCH_X86,UC_MODE_32);u=self.u
        self.extra_hooks={};self.next_storage=0x10070000
        self.record_nodes=None
        u.mem_map(0x400000,(size+4095)&~4095);u.mem_write(0x400000,data[:4096])
        sections=struct.unpack_from('<H',data,pe+6)[0];opt_size=struct.unpack_from('<H',data,pe+20)[0]
        for i in range(sections):
            _,_,rva,length,offset=struct.unpack_from('<8sIIII',data,opt+opt_size+i*40)
            if length:u.mem_write(0x400000+rva,data[offset:offset+length])
        u.mem_map(0,4096);u.mem_map(0x10000000,0x100000);u.mem_map(0x20000000,0x200000)
        u.hook_add(UC_HOOK_CODE,self.hook)
        self.call(0x4023f0)
    def hook(self,u,a,size,data):
        if a==0x10001000:u.emu_stop();return
        if a==0x421310 and self.record_nodes is not None:
            self.record_nodes.append(self.floats(self.ints(u.reg_read(UC_X86_REG_ESP)+4,1)[0],3))
        if a in self.extra_hooks:
            argc,pop,fn=self.extra_hooks[a]
            sp=u.reg_read(UC_X86_REG_ESP);ret=self.ints(sp,1)[0]
            result=fn(u.reg_read(UC_X86_REG_ECX),self.ints(sp+4,argc))
            u.reg_write(UC_X86_REG_EAX,result or 0)
            u.reg_write(UC_X86_REG_ESP,sp+4+pop*4);u.reg_write(UC_X86_REG_EIP,ret)
            return
        if a not in [0x46ff00,0x46f980,0x46bc15]:return
        sp=u.reg_read(UC_X86_REG_ESP);ret=self.ints(sp,1)[0]
        if a==0x46ff00:
            dst,value,count=self.ints(sp+4,3);u.mem_write(dst,bytes([value&255])*count);u.reg_write(UC_X86_REG_EAX,dst)
        elif a==0x46f980:
            dst,src,count=self.ints(sp+4,3);u.mem_write(dst,bytes(u.mem_read(src,count)));u.reg_write(UC_X86_REG_EAX,dst)
        u.reg_write(UC_X86_REG_ESP,sp+4);u.reg_write(UC_X86_REG_EIP,ret)
    def ints(self,a,n):return struct.unpack('<'+'I'*n,self.u.mem_read(a,n*4))
    def floats(self,a,n):return struct.unpack('<'+'f'*n,self.u.mem_read(a,n*4))
    def call(self,va,args=(),this=0):
        sp=0x201ff000;self.u.mem_write(sp,struct.pack('<'+'I'*(len(args)+1),0x10001000,*args))
        self.u.reg_write(UC_X86_REG_ESP,sp);self.u.reg_write(UC_X86_REG_ECX,this)
        try:self.u.emu_start(va,0x10001000,count=1000000)
        except Exception as e:raise RuntimeError(f'Original EIP={self.u.reg_read(UC_X86_REG_EIP):x}') from e
        return self.u.reg_read(UC_X86_REG_EAX)
    def spline(self,nodes,merge=False):
        s=0x10010000;storage=0x10020000
        self.u.mem_write(s,struct.pack('<III f I',0,len(nodes),0,0,storage))
        self.u.mem_write(storage,b'\0'*(len(nodes)*28))
        for node in nodes:
            self.u.mem_write(0x10030000,struct.pack('<3f',*node));self.call(0x421310,[0x10030000],s)
        if merge:self.call(0x421770,[],s)
        records=[self.floats(storage+i*28,7) for i in range(len(nodes))]
        samples=[]
        for step in range(101):
            self.u.mem_write(0x10030000,struct.pack('<f',step/100));self.call(0x421970,[0x10030010,0x10030000],s)
            samples.append(self.floats(0x10030010,3))
        return {'nodes':nodes,'merge':merge,'records':records,'distance':self.floats(s+12,1)[0],'samples':samples}
    def dragon_paths(self):
        def init(s,a):
            count=a[0];storage=self.next_storage;self.next_storage+=0x1000
            self.u.mem_write(s,struct.pack('<IIIfI',0,count,0,0,storage))
            self.u.mem_write(storage,b'\0'*(count*28))
        def setpos(head,a):self.u.mem_write(head+0x1c,bytes(self.u.mem_read(a[0],12)))
        self.extra_hooks={0x421210:(1,1,init),0x4212d0:(0,0,lambda s,a:None),
                          0x428d80:(1,1,setpos),0x4227a0:(1,0,lambda s,a:0)}
        result=[]
        for name,method,far in [('swim1',0x42b840,False),('swim2',0x42bab0,True),
                                ('wave1',0x42bd10,False),('wave2',0x42bfd0,True),
                                ('straight1',0x42c290,False),('straight2',0x42c600,True)]:
            h=0x10050000;self.u.mem_write(h,b'\0'*0x2910)
            self.u.mem_write(h+0x10,struct.pack('<3f',100,-25,1060))
            for initref in [0x42ab50,0x42b030,0x42b340]:self.call(initref,[],h)
            initial=self.floats(h+(0x1a0+24 if far else 0x140),3)
            self.u.mem_write(h+0x1c,struct.pack('<3f',*initial));self.u.mem_write(h+0x58,struct.pack('<I',1))
            samples=[];maxstep=0;previous=initial
            self.record_nodes=[]
            for tick in range(1,10000):
                self.u.mem_write(h+12,struct.pack('<I',tick));self.call(method,[],h)
                position=self.floats(h+0x1c,3)
                maxstep=max(maxstep,sum((a-b)**2 for a,b in zip(previous,position))**.5);previous=position
                done=self.ints(h+12,1)[0]==0
                if tick<=3 or tick%100==0 or done:samples.append({'tick':tick,'pos':position})
                if done:break
            else:raise RuntimeError('Path did not finish')
            result.append({'name':name,'initial':initial,'nodes':self.record_nodes,'frames':tick,'max_step':maxstep,'samples':samples})
            self.record_nodes=None
        self.extra_hooks={}
        return result
    def dragon_encounter(self):
        h=0x10050000;game=0x10042000;hero_a=0x10041000;hero_b=0x10041100
        camera=0x10043000;vtable=0x10040000
        self.u.mem_write(h,b'\0'*0x2910)
        self.u.mem_write(h,struct.pack('<III',vtable,game,1))
        self.u.mem_write(vtable+0x14,struct.pack('<I',0x42aaa0))
        self.u.mem_write(game+0xa0,struct.pack('<II',hero_a,hero_b))
        self.u.mem_write(h+0x10,struct.pack('<3f',100,-25,1060))
        self.u.mem_write(h+0x78,struct.pack('<I',1))
        self.u.mem_write(hero_a,struct.pack('<I3f',1,100,0,1220))
        self.u.mem_write(hero_b,struct.pack('<I3f',0,140,0,1220))
        self.u.mem_write(camera,struct.pack('<3f',100,0,1380))
        for initref in [0x42ab50,0x42b030,0x42b340]:self.call(initref,[],h)
        self.u.mem_write(h+0x1c,bytes(self.u.mem_read(h+0x140,12)))
        def init(s,a):
            storage=self.next_storage;self.next_storage+=0x1000
            self.u.mem_write(s,struct.pack('<IIIfI',0,a[0],0,0,storage))
            self.u.mem_write(storage,b'\0'*(a[0]*28))
        def setpos(head,a):self.u.mem_write(head+0x1c,bytes(self.u.mem_read(a[0],12)))
        libc=ctypes.CDLL(None);libc.srand(2)
        self.extra_hooks={
            0x421210:(1,1,init),0x4212d0:(0,0,lambda s,a:None),
            0x428d80:(1,1,setpos),0x4227a0:(1,0,lambda s,a:libc.rand()%a[0]),
            0x446440:(0,0,lambda s,a:self.ints(s,1)[0]),
            0x446390:(0,0,lambda s,a:s+4),
            0x428dc0:(0,0,lambda s,a:None),0x428ea0:(1,1,lambda s,a:0),
            0x42b660:(3,3,lambda s,a:None),0x434c40:(0,0,lambda s,a:camera),
            0x426a70:(3,3,lambda s,a:None),0x431aa0:(3,3,lambda s,a:None)}
        samples=[]
        for tick in range(1,8001):
            if tick==101:self.u.mem_write(hero_a+4,struct.pack('<3f',100,0,1380))
            self.call(0x42a460,[],h)
            if tick<=5 or tick%100==0 or tick in [28,838,839]:
                samples.append({'tick':tick,'pos':self.floats(h+0x1c,3),
                                'pitch':self.floats(h+0x30,1)[0],'yaw':self.floats(h+0x34,1)[0],
                                'frame':self.ints(h+0x4c,1)[0],'battle':self.ints(h+0x58,1)[0]})
        self.extra_hooks={}
        return samples


def point(v):
    def number(x):
        s=format(x,'.9g')
        return s+('f' if '.' in s or 'e' in s.lower() else '.0f')
    return '{'+', '.join(number(x) for x in v)+'}'

def write_header(path,cases,routes,encounter,digest):
    lines=['#pragma once', '// Generated by original_dragon_oracle.py from original x86 execution.',
           '// Original MageBros.exe SHA256: '+digest, '#include <vector>',
           'namespace dragon_reference {',
           'struct Point { float x, y, z; };',
           'struct SplineCase { std::vector<Point> nodes; bool merge; float distance; std::vector<Point> samples; };',
           'struct RouteSample { int tick; Point position; };',
           'struct RouteCase { const char* name; Point initial; int frames; std::vector<RouteSample> samples; };',
           'struct EncounterSample { int tick; Point position; float pitch, yaw; int frame, battle; };',
           'inline const std::vector<SplineCase> kSplines = {']
    for c in cases:
        distance=point([c['distance']])[1:-1]
        lines+=['    { {'+', '.join(point(v) for v in c['nodes'])+'}, '+str(c['merge']).lower()+', '+distance+', {']
        lines+=['        '+point(v)+',' for v in c['samples']]
        lines+=['    } },']
    lines+=['};','inline const std::vector<RouteCase> kRoutes = {']
    for r in routes:
        lines+=['    { "'+r['name']+'", '+point(r['initial'])+', '+str(r['frames'])+', {']
        lines+=['        {'+str(v['tick'])+', '+point(v['pos'])+'},' for v in r['samples']]
        lines+=['    } },']
    lines+=['};','inline const std::vector<EncounterSample> kEncounter = {']
    for v in encounter:
        lines+=['    {'+str(v['tick'])+', '+point(v['pos'])+', '+point([v['pitch'],v['yaw']])[1:-1]+', '+str(v['frame'])+', '+str(v['battle'])+'},']
    lines+=['};','} // namespace dragon_reference','']
    path.write_text('\n'.join(lines))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    parser.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[3])
    args=parser.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    oracle=Oracle(args.root)
    cases=[oracle.spline([(20,-30,980),(20,-70,1060),(20,-30,1140),(100,-70,1220),(180,-30,1140),(180,-70,1060),(180,-30,980),(100,-70,900),(20,-30,980)],True),
           oracle.spline([(10,20,30),(90,70,100),(140,-10,200),(20,-70,310)]),
           oracle.spline([(10,20,30),(90,70,100)])]
    routes=oracle.dragon_paths();encounter=oracle.dragon_encounter()
    (args.output/'original_spline_samples.json').write_text(json.dumps(cases,indent=2))
    (args.output/'original_dragon_paths.json').write_text(json.dumps(routes,indent=2))
    (args.output/'original_dragon_encounter.json').write_text(json.dumps(encounter,indent=2))
    digest=hashlib.sha256((args.root/'baseline_stage1/original/MageBros.exe').read_bytes()).hexdigest()
    write_header(args.output/'original_dragon_reference.hpp',cases,routes,encounter,digest)
    print('Captured',sum(len(c['samples']) for c in cases),'spline samples and',len(routes),'complete dragon routes')
    for route in routes:print(route['name'],route['frames'],'frames; max step',route['max_step'])

if __name__=='__main__':main()
