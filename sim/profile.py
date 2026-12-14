#!/usr/bin/env python3
# Which functions a "profile" run of sim/build/shot spent its instructions in,
# and its cycles (cycles.bin, next to profile.bin, when it is there).
#   sim/profile.py omega/preview.elf out/shots/profile.bin
import struct,subprocess,bisect,collections,sys
syms=[]
for l in subprocess.run(['arm-none-eabi-nm','-n',sys.argv[1]],capture_output=True,text=True).stdout.split('\n'):
    p=l.split()
    if len(p)==3 and p[1] in 'tTwW': syms.append((int(p[0],16),p[2]))
syms.sort(); addrs=[a for a,_ in syms]
d=open(sys.argv[2],'rb').read(); pcs=struct.unpack('<%dI'%(len(d)//4),d)
import os
cf=os.path.join(os.path.dirname(sys.argv[2]),'cycles.bin')
cyc=struct.unpack('<%dH'%len(pcs),open(cf,'rb').read()[:2*len(pcs)]) if os.path.exists(cf) else [1]*len(pcs)
c=collections.Counter(); n=collections.Counter()
for pc,cy in zip(pcs,cyc):
    i=bisect.bisect_right(addrs,pc&~1)-1
    k=syms[i][1] if i>=0 else hex(pc)
    c[k]+=cy; n[k]+=1
tot=sum(c.values()); ti=len(pcs)
print('cycles  instrs  function')
for k,v in c.most_common(25): print('%6.2f%% %6.2f%% %s'%(100*v/tot,100*n[k]/ti,k))
