#!/usr/bin/env python3
"""Verify original enemy health and damage. Requires Unicorn and original_map_oracle."""
from pathlib import Path
import sys,struct,json,re
root=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(root/'recovered/vulkan/tests'))
from original_map_oracle import Oracle
from unicorn.x86_const import UC_X86_REG_ESP,UC_X86_REG_ECX,UC_X86_REG_EAX
original=Oracle(root)
u=original.uc
enemy=0x10018000;game=0x10011000;app=0x10012000;camera=0x10020000;look=0x10021000;damage=0x10022000;model=0x10019000
original.hooks[original.symbols['XCamera::GetLookAtPos']]=(0,lambda this,args:look)
original.hooks[original.symbols['XApplication::PlaySoundA']]=(3,lambda this,args:0)
original.hooks[original.symbols['JObject3DX::UseWhiteMaterial']]=(1,lambda this,args:0)
u.mem_write(game+4,struct.pack('<I',app));u.mem_write(game+0x90,struct.pack('<I',camera));u.mem_write(look,struct.pack('<fff',0,0,1000));u.mem_write(damage,struct.pack('<fff',100,0,960))
def call(name):
 sp=0x201ff000;u.mem_write(sp,struct.pack('<II',0x10001000,damage));u.reg_write(UC_X86_REG_ESP,sp);u.reg_write(UC_X86_REG_ECX,enemy);u.emu_start(original.symbols[name],0x10001000,count=10000)
def init(health,damagable=1):
 u.mem_write(enemy,b'\0'*256);u.mem_write(enemy+4,struct.pack('<I',game));u.mem_write(enemy+0x10,struct.pack('<I',1));u.mem_write(enemy+0x40,struct.pack('<i',health));u.mem_write(enemy+0x50,struct.pack('<I',damagable));u.mem_write(enemy+0x64,struct.pack('<I',model))
def integer(offset):return struct.unpack('<i',u.mem_read(enemy+offset,4))[0]
count=0
for health in [1,2,3,4,5,10,20,30,45,51,60,120]:
 init(health)
 for hit in range(1,health+1):
  call('XEnemyBase::_Damage');count+=1
  assert integer(0x40)==health-hit
  assert integer(0x4c)==12 # Flash never blocks the next hit.
  assert integer(0x10)==(2 if hit==health else 1)
init(7,0);call('XEnemyBase::_Damage');assert integer(0x40)==7 and integer(0x10)==1
for cls in ['XEnemy_Turtle','XEnemy_Ghost']:
 init(99999)
 for _ in range(200):call(cls+'::_Damage')
 assert integer(0x40)==99999 and integer(0x10)==1
print('PASS original x86:',count,'consecutive damaging impacts; 1 HP per hit; flash does not grant invulnerability; turtle/ghost do not lose health')
# Verify that the health-writing instruction bytes in the disassembly are
# actually present at the recorded original EXE addresses.
exe=original.exe;pe=struct.unpack_from('<I',exe,0x3c)[0];opt_size=struct.unpack_from('<H',exe,pe+20)[0];sections=struct.unpack_from('<H',exe,pe+6)[0]
def at_va(va,n):
 rva=va-0x400000
 for i in range(sections):
  _,_,start,size,offset=struct.unpack_from('<8sIIII',exe,pe+24+opt_size+i*40)
  if start<=rva<start+size:return exe[offset+rva-start:offset+rva-start+n]
 raise ValueError(hex(va))
records=json.loads((root/'analysis/enemy_health_patch127.json').read_text())['original_health_instructions']
lines={line[:8]:line for line in (root/'disassembly/XEnemy.asm').read_text().splitlines() if re.match(r'^[0-9a-f]{8} ',line)}
for r in records:
 line=lines[r['instruction']];encoded=bytes.fromhex(re.match(r'^[0-9a-f]{8}\s+((?:[0-9a-f]{2}\s+)+)',line)[1]);assert at_va(int(r['instruction'],16),len(encoded))==encoded
 assert struct.unpack('<I',encoded[-4:])[0]==r['health']
print('PASS original EXE:',len(records),'health-setting instructions verified byte-for-byte')
