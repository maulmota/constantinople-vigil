"""Place the seven released actors on one scale for a front or rear review."""
import argparse
from proof import *

# Yaw offsets keep the primary weapon off the face and show each grip.
FIGHTERS=[
    ('martim',11),('toxotes',-8),('kandelaptes',7),('varangian',-18),
    ('spatharios',6),('melodos',-10),('alchemist',-18)]
MOVES=[('thrust_1',.175),('idle_combat',.16),('idle_combat',.16),
       ('keel_splitter',.21),('sabre_2',.11),('peal',.29),('jet_1',.18)]

def roster(label,*,reverse=False,action=False,grade=0):
    group=Inspection()
    doc=group.writer.doc
    cursor=0.
    for i,(kind,yaw) in enumerate(FIGHTERS):
        start=len(doc.get('nodes',[]))
        clip,t=MOVES[i] if action else ('idle',.28+i*.043)
        group.actor(kind,clip,t,(180.-yaw if reverse else yaw),
                    grade,scale=SCALE[kind])
        parts=doc['nodes'][start:]
        def bounds(node):
            p=doc['meshes'][node['mesh']]['primitives'][0]
            a=doc['accessors'][p['attributes']['POSITION']]
            return np.array([a['min'],a['max']])
        boxes=np.array([bounds(node) for node in parts])
        feet=np.array([bounds(node)[0,1] for node in parts if node['name'] in ('Cobbler','Hide')])
        low=boxes[:,0].min(0)
        high=boxes[:,1].max(0)
        floor=min(feet) if len(feet) else low[1]
        separation=cursor-low[0]
        for node in parts:
            node['name']=kind+' '+node['name']
            node['translation']=[separation,-float(floor),0.]
        print(kind,'width / top / low',np.round([high[0]-low[0],high[1]-floor,low[1]-floor],3),flush=True)
        cursor+=high[0]-low[0]+.15
    group.save(label)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('label')
    parser.add_argument('--back',action='store_true')
    parser.add_argument('--action',action='store_true')
    parser.add_argument('--grade',type=int,choices=range(4),default=0)
    args=parser.parse_args()
    roster(args.label,reverse=args.back,action=args.action,grade=args.grade)
