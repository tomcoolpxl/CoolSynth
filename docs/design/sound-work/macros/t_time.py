import time,sys
sys.path.insert(0,".")
import fixlab as L
B=L.blocks("orig")
t=time.time()
p,tn,k=L.held_note_render(B[("Engine Room","Pure Sub")]["text"],"t")
print(p,time.time()-t)

