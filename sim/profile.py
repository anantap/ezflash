#!/usr/bin/env python3
# Which functions a "profile" run of sim/build/shot spent its instructions in.
#   sim/profile.py omega/preview.elf out/shots/profile.bin
import struct,subprocess,bisect,collections,sys
syms=[]
for l in subprocess.run(['arm-none-eabi-nm','-n',sys.argv[1]],capture_output=True,text=True).stdout.split('\n'):
    p=l.split()
    if len(p)==3 and p[1] in 'tTwW': syms.append((int(p[0],16),p[2]))
syms.sort(); addrs=[a for a,_ in syms]
d=open(sys.argv[2],'rb').read(); pcs=struct.unpack('<%dI'%(len(d)//4),d)
c=collections.Counter()
for pc in pcs:
    i=bisect.bisect_right(addrs,pc&~1)-1
    c[syms[i][1] if i>=0 else hex(pc)]+=1
tot=len(pcs)
for k,v in c.most_common(25): print('%6.2f%% %s'%(100*v/tot,k))
