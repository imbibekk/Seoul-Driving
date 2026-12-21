"""Terrain used for the modeled southern abutment of Hangang Bridge."""
import numpy as np

# South abutment of Hangang Bridge. A 50 m DEM spans the highway,
# water and crest. Model the lower embankment inside the river corridor.
# The terrace stops at the approach, before the first surface connection.
def shelf(xy,height):
    low=(xy[:,0]>-1990.)&(xy[:,0]<-1650.)&(xy[:,1]>6530.)&(xy[:,1]<6760.)
    if not np.any(low):return height
    p=xy[low]-[-1821.067,6672.436]
    along=p[:,0]*.924+p[:,1]*.382
    bank=p[:,1]*.924-p[:,0]*.382
    def curve(x):
        z=np.clip(x,0.,1.)
        return z*z*(3.-2.*z)
    w=curve((143.-abs(along))/65.)*curve((15.-bank)/9.)*curve((bank+72.)/30.)
    z=height.copy()
    z[low]+=np.minimum(0.,-34.8-height[low])*w
    return z

