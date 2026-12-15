"""Shared metric eye, target and full-frame focal length for both renderers."""
import math
def camera_set(grade):
 def eye(x,y,h):
  return (x,y,grade[250+round(.5*y)][300+round(.5*x)]+h)
 def portrait(x,y,h,a,b,c):
  q=eye(x,y,h)
  return (q,tuple(s+4*(t-s) for s,t in zip(q,(a,b,c))))
 # Initial chase view. Match the pawn spring offset, pitch and FOV.
 pitch=math.radians(9)
 target=eye(-51,-6,1.49)
 driver=(-51-6.9*math.cos(pitch),-6,target[2]+6.9*math.sin(pitch))
 return {
  'nine':['Exit9',(-9.75,4.83,1.78),(.4,3.17,2.26),35],
  'matching':['Exit9Side',eye(-6.96,7.78,1.82),eye(-1.81,1.71,2.01),25],
  'road':['Boulevard',eye(-44.73,-3.81,1.9),eye(1,-5.38,4.83),31],
  'chase':['Driver',driver,target,18/math.tan(math.radians(36))],
  'across':['LGPalace',(-24,-27.53,.39),(8,5,10.5),26],
  'eland':['Eland153',eye(-20,5,1.83),eye(16,-40,13.2),33],
  'mirae':['Mirae166',eye(165.3,-9.8,1.76),eye(141,14.8,14.7),24],
  'shelter':['Bus271',eye(179,-10.2,1.67),eye(200,-17.1,2.04),36],
  'heart':['RedRoad',eye(-5.28,99.44,1.735),eye(-3.66,79.8,5.7),25],
  'booths':['Market',eye(-10.08,14.25,1.81),eye(-2,25,3.16),27],
  'walkway':['FashionStreet',eye(6.9,95.3,1.805),eye(54,96.3,4.37),30],
  'site1':['Busking',eye(62.49,88.45,1.8),eye(72.12,88.09,1.78),35],
  'stall':['Bakery',eye(-4.82,25.5,1.77),eye(1.66,28.65,1.699),29],
  'vendor':['Bunsik',eye(-4.93,34.9,1.77),eye(2.33,36.14,1.35),28],
  'eight':['Exit8Steps',eye(150.25,7.22,1.745),eye(141.65,3.54,2.52),26],
  'eightSide':['Exit8Street',eye(152.45,-.54,1.81),eye(138.3,4.05,3.04),26],
  'lanes':['SignalEast',eye(135.63,-4.33,2.27),eye(165,-5.43,2.34),32],
  'island':['MedianEast',eye(64.83,-8.08,2.35),eye(101,-9.83,2.06),31],
  'emporium':['PalaceEntry',eye(19.24,2.94,1.82),(25.85,11.74,4.27),22],
  'aisle':['PalaceShop',(23.33,15.18,3.49),(32.2,16.43,3.22),22],
  'portico':['PalaceWalk',eye(31.63,1.79,1.80),(29,11.31,4.93),22],
  'side':['Exit9Canopy',eye(0.13,9.75,1.8),(12.6,-41,13.45),20],
  'bank':['Yanghwa151',eye(-10.7,-6.4,1.72),eye(-21,-41,7.04),30],
  'duo':['YanghwaBoards',eye(-8.24,2.81,1.8),(-5.4,-41,14.8),21.4],
  'ginkgo':['YanghwaGinkgo',eye(-21.4,3.39,1.75),eye(-2.17,1.34,3.12),28],
  'zelkova':['PlazaTrees',eye(29.25,91.57,1.79),eye(48.9,96.95,3.28),30],
  'grove':['WestboundTrees',eye(60.9,4.36,1.76),eye(20.3,1.12,4.17),33],
  'ambassador':['Mercure144',eye(-146.7,-30.7,1.73),eye(-89,10,36.05),20],
  'lotte':['Lotte141',eye(-180.5,5.35,1.75),eye(-108,-40,40.25),20.2],
  'hongik':['HongikCrossing',eye(-200,-5.89,2.12),eye(-108,-12.35,15),22.7],
  'arcade':['MercureArcade',eye(-108.3,3.54,1.78),eye(-95.2,9.84,5.11),21],
  'directory':['Exit9Guide',eye(-5.63,2.87,1.726),eye(.55,-3.57,2.03),36],
  'commute':['Exit9Walk',eye(-.68,7.43,1.726),eye(8.61,1.89,2.72),32],
  'stripe':['ElandTower',eye(-25.47,-.38,1.85),eye(13,-40,25.93),20.1],
  'sneakers':['ShoeWindow',eye(18.17,-34.2,1.73),eye(10.3,-40.54,2.45),27],
  'escalator':['MallEntrance',eye(25.77,-34.87,1.86),eye(22.18,-41.45,2.04),25.1],
  'boutique':['StandOil',eye(-20.92,-31.06,1.81),(-20.133,-41.94,.248),20.25],
  'leather':['CarryDisplay',(-21.46,-44.476,-.03),(-23.227,-50.51,-.55),23.3],
  'atrium':['MediaCourt',(-19.44,-42.94,-.03),(-15.72,-48.412,-1.479),22.3],
  'facet':['Facade151',eye(-16.512,.37,1.87),(-19.83,-40.2,14.28),21.4],
  'alley':['YanghwaLane',eye(-5.74,-33,1.68),eye(-5.59,-55,3.762),25],
  'passage':['WorldCupApproach',eye(-3.61,-50.4,1.76),eye(-6.98,-71.2,3.12),26],
  'turn16':['ThaiCorner',eye(-7.61,-67.81,1.72),eye(-13.96,-82.64,3.18),26],
  'back':['YanghwaReturn',eye(-6.14,-70.2,1.72),eye(-5.39,-44.7,3.21),25],
  'nineled':['Tower152',eye(-1.61,8.31,1.82),eye(-16.12,15.47,17.28),20.25],
  'row152':['Stores152',eye(-1.94,20.59,1.72),eye(-16.5,21.32,5.52),20.02],
  'shoedoor':['Door152',eye(-10.64,10.39,1.76),eye(-16.49,15.72,2.76),23.5],
  'avenue':['Avenue152',eye(3.1,-23.27,2.347),eye(-16.13,14.97,13.033),25.3],
  'scarlet':['Topline148',eye(-27.34,-34.4,1.71),eye(-52.8,10.97,14.96),25.68],
  'tracks':['Sport148',eye(-46.03,4.19,1.726),eye(-53.3,10.93,3.805),21.87],
  'bend':['Corner148',eye(-32.27,6.16,1.81),eye(-44.364,13.5,5.827),22.2],
  'mirror':['Drive148',eye(-78.4,-20.7,1.61),eye(-52.74,9.8,15.61),21.08],
  'music':['Headphones',*portrait(8.121,4.419,1.702,6.584,5.36,1.945),50],
  'wool':['WinterCoat',*portrait(-10.16,18.16,1.72,-9.31,19.66,2.097),49],
  'satchel':['Satchel',*portrait(-4.34,-.453,1.726,-4.83,1.33,1.577),49.7],
  'steelcar':['Coachwork',*portrait(-55.4,-2.583,1.552,-51,-6.,-.264),34.51],
  'arrive271':['Inbound271',eye(32.72,-14.155,1.563),eye(20.774,-12.46,1.611),44.1],
  'coach271':['Side271',eye(29.43,-6.85,1.604),eye(19.98,-12.75,1.68),31.75],
  'door271':['Platform271',eye(195.47,-18.416,1.812),eye(201.38,-15.734,1.701),22.31],
  'tail271':['Outbound271',eye(6.7,-8.33,1.591),eye(15.64,-12.125,1.69),35.54]
 }
