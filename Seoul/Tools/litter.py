"""Small curled leaves on the actual pavement. Test height at each point."""
def understorey():
 global group
 rng=random.Random(1197)
 for name,c in [('Ochre','a38433'),('Spent','594630'),('Citron','aba446')]:mat(name,c,.266,.04)
 faces=np.concatenate([np.frombuffer(a,'<f4').reshape(-1,3,5)[:,:,:3].astype('f8') for name,parts in meshes.items() if name.startswith('Ground_') for key,a in parts.items() if key in ('Pavers','RedRoad')])
 tree=sh.STRtree(sh.polygons(faces[:,:,:2]))
 def ground_leaf(x,y,a,size,kind):
  coord=np.array([(0,-.67),(-.11,-.21),(-.51,-.01),(-.46,.28),(-.19,.49),(0,.34),(.23,.47),(.48,.28),(.5,.03),(.11,-.21),(0,.004)]) if kind=='Ginkgo' else np.array([(0,-.72),(-.23,-.22),(-.26,.16),(-.09,.49),(0,.59),(.18,.41),(.28,-.02),(.16,-.27),(0,0)])
  coords=coord@np.array([[cos(a),sin(a)],[-sin(a),cos(a)]])*size+[x,y]
  ids=tree.query(sh.Point(x,y),predicate='intersects')
  if not len(ids):return
  p,q,r=faces[ids[0]];n=np.cross(q-p,r-p)
  heights=p[2]-((coords-p[:2])@n[:2])/n[2]+.003
  heights+=.006*(coord[:,0]**2*4)
  heights[-1]+=.004
  leaf=np.column_stack((coords,heights));m=rng.choice(['Ochre','Spent','Spent','Citron'])
  for j in range(len(leaf)-1):
   tri(m,leaf[-1],leaf[(j+1)%(len(leaf)-1)],leaf[j],[(0.,0.),(1.,0.),(0.,1.)])
 for model,x,y,z,_ in objects:
  if not model.startswith('Tree') or abs(x)>175 or not -39<y<110:continue
  group='LeafFall_%d_%d'%(int((x+180)//52),int((y+62)//52))
  for j in range(31):
   a=rng.uniform(0,2*pi);l=.603+min(3.6,rng.expovariate(1.45))
   ground_leaf(x+l*cos(a),y+l*sin(a),a+.51,rng.uniform(.045,.119),'Ginkgo' if 'Ginkgo' in model else 'Zelkova')
understorey()
