"""Makes the grain texture as JPEG frequencies, divided by the A7's own quantiser steps. mktile.py photo.jpg tile.bin tile.npy size [patches, 16] [shared edge in pixels, 5]
size: grain radius in pixels (blur sigma). Stored at TOP brightness levels of spread; grainjpg's level n of 15 gives n/15 of it."""
import sys,struct,numpy as np
from scipy.fft import dctn
TOP=12.0
Z=[0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63]
def texture(size,P=16,band=5,n=256,seed=7):
    """P patches, below each other. Their noise is the same within `band` pixels of the edge, so any patch fits beside any other."""
    f=np.hypot(*np.meshgrid(np.fft.fftfreq(n),np.fft.fftfreq(n))); r=np.random.default_rng(seed)
    lo=np.exp(-2*(np.pi*f*size)**2)*(1-np.exp(-(f*60)**2))         # grain of that size, without slow clouds
    w=r.normal(size=(P,n,n)); i=np.arange(n); e=np.minimum(i,n-1-i)<band; m=e[:,None]|e[None,:]; w[:,m]=w[0][m]
    t=np.fft.ifft2(np.fft.fft2(w)*lo).real; return (t/t.std()).reshape(P*n,n)
if __name__=='__main__':
    d=open(sys.argv[1],'rb').read(); i=2
    while d[i+1]!=0xDB: i+=2+struct.unpack('>H',d[i+2:i+4])[0]
    q=np.zeros(64); q[:]=list(d[i+5:i+69])                          # already in zigzag order
    t=texture(float(sys.argv[4]),*map(int,sys.argv[5:7])); np.save(sys.argv[3],t)
    b=t.reshape(-1,8,32,8).transpose(0,2,1,3); c=dctn(b,axes=(2,3),norm='ortho').reshape(-1,32,64)[:,:,Z]
    r=np.rint(c*TOP/q); print('size',sys.argv[4],'clipped',(abs(r)>127).sum(),'non-zero per block at full strength',round(float((r!=0).sum(2).mean()),1))
    r=np.clip(r,-127,127).astype(int).reshape(-1,64); off=[0]; ent=[]
    for b in r:                                                     # each block as a list: frequency 0 first, then the others, strongest first
        k=np.nonzero(b[1:])[0]+1; k=k[np.lexsort((k,-b[k],-abs(b[k])))]; ent+=[int(b[0])*256]+[int(b[j])*256+int(j) for j in k]; off.append(len(ent))
    open(sys.argv[2],'wb').write(q.astype(np.uint8).tobytes()+np.array(off,'<u4').tobytes()+np.array(ent,'<i2').tobytes())    # the steps it was made for, where each list starts, the lists
