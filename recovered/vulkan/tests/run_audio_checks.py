#!/usr/bin/env python3
"""Focused portable audio-mixing and per-slot volume persistence checks."""
import concurrent.futures
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


def main():
    root=Path(__file__).resolve().parents[3]
    vulkan=root/'recovered/vulkan'
    flags=shlex.split(os.environ.get('CXX','g++'))+[
        '-std=c++17','-O1','-g','-DMAGEBROS_ANALYSIS_TEST','-DNOMINMAX',
        '-DMAGEBROS_VULKAN_MENU_ONLY','-I',str(vulkan/'menu/compat'),
        '-I',str(root/'recovered/include')]
    menu=['menu/menu_compat.cpp','../src/XTitle.cpp','../src/XGame.cpp',
          '../src/JSprite.cpp','../src/JAscii.cpp','../src/JStandard_Round.cpp',
          '../src/XStatus_Reset.cpp','../src/JMidi.cpp']
    tests=['test_audio_settings','test_file_saves','test_menu','test_sound_mixer']
    with tempfile.TemporaryDirectory(prefix='magebros-audio-') as temporary:
        out=Path(temporary)
        jobs=[(vulkan/s,out/f'menu_{i}.o') for i,s in enumerate(menu)]
        jobs += [(vulkan/'tests'/f'{s}.cpp',out/f'{s}.o') for s in tests]
        def compile_one(job):
            subprocess.run(flags+['-c',str(job[0]),'-o',str(job[1])],check=True)
        with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
            list(pool.map(compile_one,jobs))
        for name in tests:
            inputs=[] if name=='test_sound_mixer' else [str(out/f'menu_{i}.o') for i in range(len(menu))]
            exe=out/name
            subprocess.run(flags+inputs+[str(out/f'{name}.o'),'-pthread','-o',str(exe)],check=True)
            if name=='test_file_saves':
                for phase in ['write','reload-delete','verify-deleted']:
                    subprocess.run([str(exe),phase,str(out/'saves')],cwd=root,check=True)
            else:
                arguments=[str(out/'audio-settings')] if name=='test_audio_settings' else []
                subprocess.run([str(exe)]+arguments,cwd=root,check=True)


if __name__=='__main__':
    main()
