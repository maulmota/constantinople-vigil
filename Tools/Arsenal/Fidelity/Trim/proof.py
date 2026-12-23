"""Two faces and two grazing angles on the same neutral plate."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parent
PROJECT=next(p for p in ROOT.parents if (p/'Tools/Arsenal/studio.py').is_file())
sys.path.insert(0,str(PROJECT/'Tools/Arsenal'))
import studio
from mathutils import Vector
s=studio.scene(False,res=1480,samples=12)
s.render.resolution_y=510
objects=studio.load(ROOT/'comparison.glb')
s.camera.location=(0.,-3.,.189)
studio.aim(s.camera,(0.,0.,.138))
s.camera.data.ortho_scale=1.075
s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.075,.087,.115,1.)
s.view_settings.exposure=-.34
studio.light('Ivory',(-.58,-1.32,1.27),43,(1.,.89,.76),1.42,1.46,(0,0,.14))
studio.light('Silver',(.95,-.88,.45),20,(.65,.79,1.),.35,.76,(0,0,.14))
studio.light('Edge',(.13,.55,.78),24,(1.,.78,.53),1.27,.31,(0,0,.14))
s.render.filepath=str(ROOT/'comparison.png')
studio.bpy.ops.render.render(write_still=True)
