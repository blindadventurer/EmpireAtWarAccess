"""Read Petroglyph MEG v1 archives (Empire at War / Forces of Corruption).
usage: meg.py list ARCHIVE [filter] | meg.py extract ARCHIVE OUTDIR [filter]"""
import struct,sys,os,re
def read(path):
    d=open(path,'rb').read()
    nn,nf=struct.unpack_from('<II',d,0); o=8
    names=[]
    for _ in range(nn):
        l,=struct.unpack_from('<H',d,o); o+=2; names.append(d[o:o+l].decode('latin1')); o+=l
    recs=[]
    for _ in range(nf):
        crc,idx,size,start,ni=struct.unpack_from('<IIIII',d,o); o+=20
        recs.append((names[ni],start,size))
    return d,recs
if __name__=='__main__':
    cmd,arc=sys.argv[1],sys.argv[2]
    d,recs=read(arc)
    if cmd=='list':
        f=sys.argv[3] if len(sys.argv)>3 else ''
        for n,s,z in recs:
            if re.search(f,n,re.I): print(z,n)
    else:
        out=sys.argv[3]; f=sys.argv[4] if len(sys.argv)>4 else ''
        for n,s,z in recs:
            if re.search(f,n,re.I):
                p=os.path.join(out,n.replace(chr(92),'/')); os.makedirs(os.path.dirname(p),exist_ok=True)
                open(p,'wb').write(d[s:s+z])
