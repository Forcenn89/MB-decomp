#!/usr/bin/env python3
"""Capture all six original wand patterns; requires unicorn and the original EXE."""
import argparse
import json
import struct
from pathlib import Path
from original_dragon_oracle import Oracle


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[3]
    oracle=Oracle(root)
    hero=0x10050000
    fire_list=0x10060000
    result={}
    for yaw in [0.0,0.1,1.4,6.2]:
        oracle.u.mem_write(hero+0x34,struct.pack("<f",yaw))
        for mode,address in enumerate([0x449120,0x449160,0x449200,0x4492c0,0x449300,0x4493a0]):
            shots=[]
            def capture(chase):
                def record(this,arguments):
                    angle=struct.unpack("<f",struct.pack("<I",arguments[1]))[0]
                    shots.append({"angle":angle,"large":arguments[2],"chase":chase})
                return record
            oracle.extra_hooks={0x448ea0:(3,3,capture(False)),0x448fe0:(3,3,capture(True))}
            oracle.call(address,[hero],fire_list)
            result[f"{yaw}_{mode}"]=shots
    args.output.write_text(json.dumps(result,indent=2),encoding="utf-8")
    print("Captured 24 original wand/yaw combinations to",args.output)

if __name__=="__main__":
    main()
