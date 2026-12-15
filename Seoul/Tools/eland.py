"""Street elevation of 153 Yanghwa-ro. Only the outline, tower height and
screen size have data anchors. The fit-out and mall-side descent are artistic."""
from eland_print import eland_print
def display_shoe(x,y,h,ang,color,detail):
 def p(a,b,c):return (x+cos(ang)*a-sin(ang)*b,y+sin(ang)*a+cos(ang)*b,h+c)
 prior=None
 for i,(a,w,t,s) in enumerate([(-.144,.029,.116,.009),(-.121,.048,.123,.001),(-.068,.049,.104,.001),(-.023,.046,.131,.004),(.044,.057,.086,0),(.111,.051,.069,.004),(.144,.021,.061,.019)]):
  now=[p(a,k*w,c) for k,c in [(-1,s),(-1,s+.031),(-.72,t-.01),(0,t),(.72,t-.01),(1,s+.031),(1,s)]]
  if prior:
   for j in range(7):
    k=(j+1)%7
    quad('Sole' if j in (0,5,6) else color,prior[j],prior[k],now[k],now[j])
  if i in [0,6]:
   for j in range(1,6):tri(color,now[0],now[j],now[j+1],[(0,0),(0,1),(1,0)])
  prior=now
 if detail:
  for j in range(5):
   a=-.018+.014*j;t=.133-.66*(a+.023)
   rod('White',p(a,-.027,t),p(a-.004,.027,t+.004),.0032,4)
  for side in [-1,1]:
   for j in range(2):
    ax=-.069+.018*j
    quad('Silver',p(ax,side*.047,.044),p(ax+.011,side*.047,.044),p(ax+.048,side*.041,.092),p(ax+.037,side*.041,.092))
  rod('Rubber',p(-.077,0,.107),p(-.078,0,.112),.028,8)

def build_eland():
 global group
 atlas=eland_print(root/'Content/Seoul/Data')
 for key,c,r,m,e in [('Spandrel','777184',.32,.44,.09),('SpandrelPale','bdb8bb',.34,.41,.12),('Fins','d2d2cd',.255,.48,.16),('Glaze153','c11222',.139,.29,.32),('BloodOrange','b51d26',.19,.36,.22),('ShopTile','dedbd3',.267,.16,.099),('Sole','f5efde',.48,.01,.16),('ElandChrome','cacfd0',.16,.84,.07),('AlumMat','929a9f',.38,.52,.08)]:
  mat(key,c,r,m,e)
 for k,g in [('Street153',.98),('Entrance153',2.7),('Print153',.34)]:mat(k,'ffffff',.315,.04,g,'ElandStreet.png')
 def sign(key,x,y,h,w,t,mt='Street153'):
  wall(mt,(x+w/2,y),(x-w/2,y),z+h,z+h+t,atlas[key])
 group='Eland153'
 seed=random.Random(153)
 base,H=tower_heights[691166536]
 z=elev(12,-40)+.15
 roof=base+H
 # Banded metal cassettes break at the curtain wall returns.
 pitch=(roof-z-29.12)/20
 for j in range(-15,20):
  h=z+29.12+j*pitch
  skin='SpandrelPale' if j%2 else 'Spandrel'
  if j>=0:
   for i in range(12):box(skin,2.314+i*2.004,-40.095,h,1.991,.34,pitch-.019)
  for i in range(12):box(skin,1.228,-41.195-2.027*i,h,.302,2.012,pitch-.019)
 for j in range(12):
  y=-41.19-2.027*j
  wall('Office' if j%4==1 else 'Glass',(1.169,y+1),(1.169,y-1),z-.53,z+4,uv(j%9))
  box('Satin',1.17,y+.99,z-.52,.24,.092,4.61)
  for k in range(3):
   box('BloodOrange',1.16,y,z+4.01+2.07*k,.21,2.01,2.062)
   box('AlumMat',1.05,y,z+4.01+2.07*k,.036,2.013,.027)
  box('Steel',1.036,y+.997,z+4.01,.031,.027,6.2)
 for i in range(6):
  x=14.22+2.02*i
  for k in range(12):
   h=z+9.84+k*3.504
   wall(seed.choice(['Glass','Glass','Glass','Office','Pane']),(x+1,-39.83),(x-1,-39.83),h,h+3.49,uv(seed.randrange(9)))
   box('AlumMat',x,-39.794,h,2,.191,.17)
 for j in range(255):
  h=z+9.94+j*.1647
  quad('Fins',(25.31,-39.56,h),(13.19,-39.56,h),(13.19,-39.698,h+.078),(25.31,-39.698,h+.078))
  wall('Fins',(25.31,-39.56),(13.19,-39.56),h-.031,h)
 for i in range(7):
  x=13.204+2.02*i
  box('AlumMat',x,-39.737,z+9.86,.133,.754,roof-z-9.82)
  box('Fins',x,-39.358,z+9.87,.152,.041,roof-z-9.81)
 box('AlumMat',13.32,-39.816,z+9.66,24.12,.803,.234)
 box('Frame',7.213,-39.88,z+9.82,12.02,.82,19.28)
 for x in (1.183,13.218):box('ElandChrome',x,-39.166,z+9.82,.063,.126,19.31)
 # The red glass podium has two large lightboxes under the suspended panels.
 group='ElandPodium'
 for i in range(12):
  x=2.341+i*2.001
  for j in range(3):
   h=z+4.05+1.87*j
   box('Glaze153' if (i+j)%5 else 'BloodOrange',x,-40.108,h,1.992,.232,1.857)
   wall('ShopGlass',(x+.994,-39.785),(x-.994,-39.785),h,h+1.86)
   if i:
    for dx in [-.067,.067]:rod('ElandChrome',(x-1+dx,-39.845,h+.053),(x-1+dx,-39.745,h+.053),.047,8)
  box('Steel',x-1,-39.881,z+4.04,.021,.182,5.61)
 for j in range(4):box('ElandChrome',13.34,-39.835,z+4.034+j*1.87,24,.108,.04)
 for x,key in [(7.94,'sp'),(18.62,'sh')]:
  box('Frame',x,-39.809,z+4.66,8.61,.461,2.652)
  box('White',x,-39.567,z+4.731,8.452,.046,2.512)
  sign(key,x,-39.537,4.75,8.417,2.47)
 for i in range(13):
  x=1.343+2*i
  box('ElandChrome',x,-38.995,z+3.933,.07,2.294,.117)
  rod('Silver',(x,-38.043,z+4.05),(x,-39.716,z+5.86),.015)
  for y in [-38.09,-39.61]:box('Satin',x,y,z+4.012,.246,.104,.049)
  if i<12:box('ShopGlass',x+1,-39,z+3.985,1.962,2.21,.026)
 box('ElandChrome',13.343,-37.871,z+3.93,24.06,.066,.115)
 box('Frame',13.34,-40,z+3.8,24.08,.68,.26)
 box('LED',13.34,-39.669,z+3.878,24,.033,.031)
 group='Shoopen'
 box('ShopTile',10.5,-43.2,z-.24,18.58,6.61,.27)
 box('White',10.5,-43.2,z+3.64,18.52,6.61,.22)
 box('White',10.55,-46.4,z,18.52,.2,3.67)
 for x in [1.48,19.56]:box('Frame',x,-43.24,z-.21,.36,6.5,4.25)
 for j in range(15):
  x=2.246+1.18*j
  y=-40.058 if j not in (9,10,11) else -40.29
  wall('ShopGlass',(x+.584,y),(x-.584,y),z+.038,z+3.01)
  box('Frame',x-.588,y+.023,z,.047,.11,3.04)
  if j in (9,12):box('Silver',x-.588,-40.091,z,.082,.422,3.055)
  if j not in (9,10,11):
   for k in range(6):box('White',x-.48+.192*k,y+.004,z+1.108,.064,.008,.029)
  for h in [.061,2.45,2.959]:box('Silver',x,y+.026,z+h,1.173,.102,.058)
  if j in (9,10,11):
   for dx in (-.454,.454):
    rod('ElandChrome',(x+dx,y+.103,z+.61),(x+dx,y+.103,z+1.77),.019)
    for h in [.71,1.67]:rod('ElandChrome',(x+dx,y,z+h),(x+dx,y+.103,z+h),.017)
 box('Frame',10.47,-40.135,z+3.01,18.07,.72,.85)
 for i in range(17):box('Steel',10.47,-39.774,z+3.038+.046*i,17.94,.025,.012)
 box('Rubber',13.99,-39.71,z+3.064,4.75,.127,.734)
 sign('low',13.99,-39.638,3.076,4.715,.712,'Entrance153')
 for x in [3.08,7.92,11.16,17.92]:
  box('White',x,-40.532,z+.735,1.02,.032,1.69)
  sign('offer' if x in (3.08,11.16) else 'new',x,-40.51,.735,1.02,1.69)
  for dx in [-.389,.389]:rod('Silver',(x+dx,-40.534,z+2.416),(x+dx,-40.534,z+3.66),.006,5)
 for y in [-40.82,-42.57,-44.51]:
  box('Steel',10.54,y,z+3.545,17.76,.062,.079)
  for i in range(19):
   x=2.09+.941*i
   rod('White',(x,y,z+3.55),(x+.065,y-.04,z+3.38),.081,8,.097)
   rod('LED',(x+.065,y-.04,z+3.38),(x+.068,y-.042,z+3.372),.084,8)
  for x in [3.4,8,12.75,17.22]:light(x,y,z+2.863,99,'ffe2bd',.78,6)
 for x in [4.8,13.98,18.43]:light(x,-39.18,z+3.17,66,'ffe8ca',.74,6)
 light(11.5,-36.9,z+11.1,165,'ff6647',2.63,22)
 group='ShoeDisplays'
 # Extrude successive instep profiles from heel to toe and add separate laces.
 def trainer(x,y,h,ang,color,detail):
  display_shoe(x,y,z+h,ang,color,detail)
 colors=['Frame','LightStone','Sole','Blue','Glaze153','Glass','Satin','White']
 def rack(x,y,n,w,detail):
  box('Steel',x,y,z+.048,w,.47,.124)
  for dx in [-w/2+.071,w/2-.071]:box('Frame',x+dx,y-.125,z+.16,.045,.061,n*.351)
  for j in range(n):
   h=.23+j*.353
   box('ShopTile',x,y,z+h,w,.461,.041)
   box('LED',x,y+.183,z+h-.014,w-.05,.029,.013)
   for i in range(int(w/.41)):
    a=x-.5*w+.247+.416*i
    trainer(a,y+.057,h+.041,seed.uniform(.03,.82),colors[(i//2+3*j+int(x))%8],detail)
    if i%3==0:sign('price',a,y+.237,h-.018,.141,.061,'Print153')
 for j in range(6):
  x=3.018+2.967*j
  box('AlumMat' if j%2 else 'LightStone',x,-46.159,z+.02,2.939,.142,3.43)
  rack(x,-45.815,7,2.89,False)
  box('Frame',x,-45.961,z+2.752,2.94,.315,.48)
  sign('strip',x,-45.79,2.86,2.867,.274)
 for x in [3.88,8.82,16.93]:
  rack(x,-43.625,4,3.406,False)
  for i in range(8):
   for j in range(2+i%3):
    a=x-1.21+i*.349
    box(['Red','Rubber','Glass'][i%3],a,-43.02,z+.031+.141*j,.32,.236,.135)
    box('White',a,-42.898,z+.073+.141*j,.089,.011,.054)
    box('AlumMat',a,-43.02,z+.137+.141*j,.324,.242,.028)
 for x in [5.41,9.43,16.38]:
  rack(x,-41.36,3,2.107,True)
  for j in range(4):
   a=x-.69+j*.446
   h=.425+j%3*.192
   rod('ShopTile',(a,-40.699,z+.036),(a,-40.699,z+h),.197,8)
   rod('AlumMat',(a,-40.699,z+h-.051),(a,-40.699,z+h),.202,8)
   trainer(a,-40.699,h+.001,.48-.24*j,colors[(j+int(x))%8],True)
   sign('price',a,-40.487,h-.097,.164,.072)
 for x in [2.54,7.484,11.45,18.475]:
  box('Frame',x,-41.574,z+.028,.27,.305,3.52)
  for a in [-.145,.145]:box('LED',x+a,-41.428,z+.158,.011,.022,3.31)
  box('Steel',x,-40.955,z+.032,.9,.184,.613)
  sign('strip',x,-40.855,.285,.877,.141)
 for i in range(15):
  box('Satin',2.135+i*1.184,-43.219,z+.026,.008,6.26,.005)
 for i in range(7):box('Silver',10.47,-40.31-i*.934,z+.026,17.684,.008,.005)
 for i in range(44):box('Frame',13.979,-40.478-.042*i,z+.037,3.48,.037,.012)
 group='MallLink'
 z=elev(22.5,-40.2)+.168
 # Architectural suggestion of the station connection, not a playable interior.
 box('Stone',22.35,-48.063,z-3.64,5.6,.291,7.86)
 box('AlumMat',22.481,-40.43,z-.169,5.17,.9,.176)
 box('Steel',22.48,-47.2,z-3.646,5,2,.417)
 box('Steel',22.481,-43.846,z+3.327,5.71,8.61,.668)
 box('AlumMat',22.48,-39.548,z+3.117,5.771,.324,.466)
 box('Rubber',22.48,-39.36,z+3.184,1.22,.092,.329)
 sign('train',22.48,-39.301,3.2,1.188,.295,'Entrance153')
 for j in range(8):
  for i in range(5):
   x=20.25+1.092*i;y=-40.13-j*1.017
   box('ShopTile',x,y,z+3.241,1.082,1.004,.095)
   if i in [1,3] and j%2==0:
    rod('Steel',(x,y,z+3.196),(x,y,z+3.249),.115,16)
    rod('LED',(x,y,z+3.194),(x,y,z+3.198),.094,16)
 for x in [19.992,24.866]:
  box('Steel',x,-44.199,z-3.82,.395,7.921,7.195)
  for j in range(7):
   for k in range(7):box('AlumMat' if k>0 else 'Frame',x,-40.853-1.061*j,z-3.75+k,.446,1.046,.984)
  box('Fins',x,-40.134,z-.154,.6,.873,3.483)
  box('Rubber',x,-39.682,z+.878,.557,.041,1.686)
  sign('rail',x,-39.653,1.534,.524,.989)
  sign('notice',x,-39.649,.967,.286,.497,'Print153')
  for i,c in enumerate(['Go','Curtain','Blue']):
   a=x-.148+.148*i
   rod(c,(a,-39.65,z+2.381),(a,-39.628,z+2.381),.059,16)
  box('Frame',x,-39.686,z+.08,.589,.042,.463)
  for i in range(5):
   a=x-.286+i*.113
   quad('Yellow',(a+.047,-39.66,z+.121),(a,-39.66,z+.121),(a+.079,-39.66,z+.496),(a+.126,-39.66,z+.496))
 box('Frame',22.432,-40.636,z+2.194,.807,.213,.814)
 sign('one',22.432,-40.521,2.204,.792,.797,'Entrance153')
 for x in [22.196,22.668]:rod('Steel',(x,-40.636,z+3),(x,-40.636,z+3.31),.017)
 box('Frame',22.42,-46.316,z+1.475,3.669,.122,.675)
 sign('dirs',22.42,-46.24,1.481,3.62,.653,'Entrance153')
 for x in [21.39,23.475]:
  for j in range(19):
   h=-max(j-2,0)*.184;y=-41.009-.357*j
   box('AlumMat',x,y,z+h-.341,1.544,.356,.348)
   box('Yellow',x,y+.158,z+h+.008,1.5,.031,.005)
   for k in range(32):box('Frame',x-.727+k*.047,y,z+h+.008,.019,.278,.005)
  for dx in [-.84,.84]:
   a=x+dx
   def pt(y,h):return (a,y,z+h)
   track=[(-40.428,.51),(-40.47,.7),(-40.59,.862),(-40.78,.949),(-41.784,.949),(-47.66,-2.106)]
   for (y,h),(Y,H) in zip(track,track[1:]):
    rod('Rubber',pt(y,h),pt(Y,H),.061,12)
    rod('ElandChrome',pt(y,h-.064),pt(Y,H-.064),.043,10)
    quad('ShopGlass',pt(y,h-.69),pt(Y,H-.69),pt(Y,H),pt(y,h))
    rod('Silver',pt(y,h-.725),pt(Y,H-.725),.135,8)
   box('AlumMat',a,-40.768,z-.104,.234,.617,.625)
   box('Frame',a,-40.446,z+.244,.182,.058,.206)
   rod('Go' if x>22 else 'Rear',pt(-40.41,.342),pt(-40.396,.342),.061,12)
 for y in [-40.362,-43.226,-46.27]:light(22.42,y,z+2.57,140,'e5f3ff',.798,6)
 # Grated threshold, anti-slip paving and raised warning dots.
 for i in range(14):
  x=20.48+.30*i
  for j in range(2):
   y=-39.165-.304*j
   s=elev(x,y)+.159
   box('Yellow',x,y,s,.292,.297,.008)
   for r in range(4):
    for c in range(4):
     a,b=x-.109+r*.072,y-.109+c*.072
     rod('Yellow',(a,b,s+.008),(a,b,s+.014),.016,6,.013)
  box('Frame',x,-39.779,elev(x,-39.779)+.157,.298,.144,.012)
  for k in range(7):box('Silver',x+.042*k-.13,-39.779,elev(x,-39.779)+.17,.018,.145,.005)
 for i in range(3):
  y=-41.25-2.214*i
  for x in [20.252,24.61]:
   box('Steel',x,y,z+.015,.036,1.852,.071)
   box('LED',x,y,z+.091,.023,1.851,.019)
 # Brushed-steel sculptural loop and low plinth on the alley side.
 box('Stone',26.407,-39.545,z-.182,1.573,1.22,.517)
 box('Frame',26.407,-39.545,z+.34,1.443,1.106,.064)
 for j in range(64):
  def loop(t):return (26.42+.602*sin(t),-39.524+.295*sin(2*t),z+1.437+1.001*cos(t))
  rod('ElandChrome',loop(pi*j/32),loop(pi*(j+1)/32),.128,20)

 group='Paradise'
 z=elev(51,-41)+.15
 for j in range(23):
  x=31.47+j*1.53
  box('Fins',x,-40.21,z+4.01,.092,.484,65.7)
  for k in range(18):
   h=z+4.11+3.615*k
   wall(seed.choice(['Glass','Curtain','Curtain','Office','BlueBlack']),(x+1.524,-40.262),(x,-40.262),h,h+3.61,uv(seed.randrange(9)))
   for sec in [0,1.04,2.94]:box('Satin',x+.75,-40.197,h+sec,1.54,.141,.068)
   if k<3:
    box('Columns',x+.76,-40.11,h,1.529,.26,.924)
    box('Leaf2',x+.76,-39.956,h+.196,1.529,.064,.452)
   elif (k+j*3)%5==2:
    for a in range(9):box('AlumMat',x+.76,-40.241,h+2.83-.105*a,1.476,.081,.063)
build_eland()
