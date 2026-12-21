"""Mirror the shipped ground-layer overrides in the offline city review.

Stored record numbers and navigation edges never change. An open lot keeps
its source geometry for provenance but has no solid or nearest-wall result.
"""
import shapely as geo
from pilot_city_model import P, read
from pilot_ground_conflicts import overlays
from pilot_heights import active as elevations
from pilot_venues import active as venues, height


class Fittings:
    def __init__(self):
        self.elevated=elevations()
        self.venues=venues()
        section=read(P/'StreetFits.json')
        self.streets=section['streets']
        self.shapes={}
        self.passages=read(P/'StreetLevels.json')
        self.coverage={}
        self.extras={}
        self.uses=set()
        self.fitted=set()
        def opened(key, reason='open street'):
            self.passages[key]=dict(name='',type=reason)
        for (tile,n),shape in overlays().items():
            name=f'b:{tile}:{n}'
            if shape is None:
                if name not in self.passages:opened(name)
            else:
                self.shapes[name]=sorted(geo.get_parts(shape),key=lambda a:-a.area)
        for row in read(P/'Spans.json')['structures']:
            name='b:'+row['tile']+':'+str(row['block'])
            self.passages[name]=dict(name=row['tags'].get('name','Elevated structure'),
                     type='elevated structure',floor=row['floor_m'],top=row['roof_m'])
        for key in section['open']:opened(key)
        for name,parts in section['residual'].items():
            self.shapes[name]=[geo.Polygon(p) for p in parts]
        # The upper terminal platform is a separate road mesh in the game.
        opened('b:2_7:258','terminal access')
        for key,row in self.venues.items():
            use=row['model']
            if use=='ground':opened(key,'open ground')
            if use=='span':
                self.passages[key]=dict(name=row['label'],type='elevated station',floor=5.6,top=12.2)
            if use=='river':self.extras[key]=dict(kind=use,levels=row['levels'],ramps=row['ramps'])
            elif use not in ('ground','span'):self.extras[key]=dict(kind=use)

    def fix(self,t,i,tag,name,typ,h,src,ring,holes):
        key=f'b:{t}:{i}'
        if key in self.elevated:
            row=self.elevated[key]
            assert row['source']==tag and abs(h-row['previous_m'])<.03
            h,src=row['register']['metres'],2
            self.uses.add(key)
        if key in self.venues:
            row=self.venues[key]
            assert row['source']==tag
            if row['model']!='ground':
                h,src=round(height(row),2),int(row['model'] in ('stadium','climb'))
                name=row['label'] or name
            self.uses.add(key)
        if key in self.passages:
            if name and self.passages[key].get('top'):
                self.passages[key]['name']=name
            if not self.passages[key].get('top'):name=''
        if key in self.shapes:
            def pack(poly):
                return [list(poly.exterior.coords)[:-1],[list(p.coords)[:-1] for p in poly.interiors]]
            shapes=self.shapes[key]
            ring,holes=pack(shapes[0])
            self.coverage[t,i]=[pack(p) for p in shapes[1:]]
        return name,typ,h,src,ring,holes

    def road(self,t,i,way,pts):
        key=f'r:{t}:{i}'
        shape=self.streets.get(key)
        if not shape:return pts,[]
        assert shape['way']==way and len(shape['axis'])==len(shape['left'])==len(shape['right'])
        self.fitted.add(key)
        return shape['axis'],[shape['left'],shape['right']]

    def check(self):
        assert self.uses==set(self.venues)|set(self.elevated)
        assert self.fitted==set(self.streets)
        assert len(self.coverage)==len(self.shapes)
        return {'heights':len(self.elevated),'sites':len(self.venues),'road_sections':len(self.fitted),
                'trimmed_footprints':len(self.shapes),'ground_exceptions':len(self.passages)}
