"""Check Blender measurements, then index full-resolution local proof frames."""
import html
import json
from PIL import Image
from inspection import Skin,Motion,read,digest
from marine import *
from views import STUDIES

DEST=PROOF/'Review'
SECTIONS=[
    ('body','Turnaround','The tarred hull and jointed oars turn as one silhouette. A runner beneath the keel takes the weight.'),
    ('head','The pilot','Two amber eyes watch beneath a waxed hood. A caged signal lamp hangs at his temple.'),
    ('detail','The oars and the skiff','Look for a line of salt on the ash and three dark depth marks between the bronze nails.'),
    ('combat','Reading the signals','Take the side with the raised ivory flag and feathered blade. Cross to the opposite side when the signal changes.'),
]
TITLES={
    'front':'Front','right_three':'Right three-quarter','right':'Right profile',
    'rear_right':'Right from behind','back':'Back','rear_left':'Left from behind',
    'left':'Left profile','left_three':'Left three-quarter','high':'Upper view',
    'low':'From below','rear_high':'High rear view','crown':'Crown of the mask',
    'eyes':'Carved ash and signal glass','bow':'Bronze cutwater','galley':'The stepped stern',
    'grasp':'Four fingers and an opposed thumb','lock':'Swivel and thole','blade':'Reading the water',
    'work_well':'The oarsman?s well','brace':'A planted catch','arrival':'Awakening','catch':'The catch',
    'pull':'Taking the weight','hit':'Heavy hit','broken':'Guard broken','fallen':'Rest on the oars',
    'early':'First signal at 0.30 s','port_raise':'Raised port blade','port':'Starboard strikes',
    'starboard':'Port strikes','signal':'Open fork on the raised yard','swap_from':'End of first stroke',
    'swap_to':'First frame of second stroke','recovery':'Both blades dip','breaker_lift':'Both signals furled',
    'breaker':'Double contact','kick':'Recoil over the bow','scull_raise':'Outward turn',
    'scull_catch':'Beginning the scull','scull_drive':'Passing the beam',
    'scull_feather':'Finishing the scull','scull_plan':'Arc from above',
}
def verify():
    skin=Skin(MODEL_BANK)
    tracks={key:Motion(skin,key) for key in skin.glb.anims}
    report=read(HERE/'measurements.json')
    assert skin.sha==report['model_sha256']
    cards=[]
    for group,rows in STUDIES.items():
        for tag,yaw,pitch,frame,clip,t in rows:
            picture=DEST/(tag+'.png')
            proof=read(picture.with_suffix('.json'))
            assert proof['model_sha256']==skin.sha,(tag,'render outdated')
            assert proof['pose']==clip and abs(proof['seconds']-t)<1e-6
            camera=proof['camera']
            assert camera['azimuth']==yaw and camera['elevation']==pitch and camera['orthographic']
            track=tracks[clip]
            i=np.argmin(abs(track.t-t))
            assert abs(track.t[i]-t)<.000001,tag
            delta=max(norm(np.array(v)-track.p[b][i]) for b,v in proof['measured'].items())*1000.
            assert delta<.01,(tag,delta)
            assert proof['ground']>-.0005,(tag,proof['ground'])
            if frame in ['body','plan']:
                assert proof['full_body_margin']>.025,(tag,proof['full_body_margin'])
            with Image.open(picture) as im:
                assert list(im.size)==proof['size'] and im.width>=1024
                im.verify()
            title=TITLES[tag.replace('mask_','').replace('body_','')]
            cards.append(dict(**proof,title=title,category=group,src=picture.name,
                             image_sha256=digest(picture),origin_error_mm=round(float(delta),6)))
    assert len(cards)==52 and len({c['shot'] for c in cards})==52
    return cards,report

def write_gallery(cards,report):
    esc=html.escape
    markup=[]
    toc=[]
    for section,title,detail in SECTIONS:
        toc.append(f'<a href="#{section}">{esc(title)}</a>')
        markup.append(f'<section id="{section}"><h2>{esc(title)}</h2><p>{esc(detail)}</p><div class="grid">')
        for i,item in enumerate(cards):
            if item['category']!=section:continue
            name=esc(item['title'])
            camera=item['camera']
            if section in ('body','head'):
                label=f'Azimuth {camera["azimuth"]:+g}° &nbsp; Elevation {camera["elevation"]:+g}°'
            else:
                label=f'{item["pose"].replace("sounder_","").replace("_"," ").title()} &nbsp; {item["seconds"]:.3f} s'
            markup.append(f'<a href="{item["src"]}" data-id="{i}"><img src="{item["src"]}" loading="lazy" alt="{name}"><strong>{name}</strong><span>{label}</span></a>')
        markup.append('</div></section>')
    data=dict(character='Sounder of the Bosporus',model_sha256=report['model_sha256'],
              renderer='Blender EEVEE with imported GLB, orthographic camera',
              size_m=HEIGHT,source='Tools/Foundry/Sounder/Model/sounder.py',shots=cards)
    (DEST/'index.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    page=TEMPLATE.replace('@TOC@',''.join(toc)).replace('@CARDS@','\n'.join(markup))
    page=page.replace('@SHA@',report['model_sha256'][:12]).replace('@TRI@',f"{report['geometry']['triangles']:,}")
    (DEST/'index.html').write_text(page,encoding='utf-8')

TEMPLATE="""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Vigil · Sounder of the Bosporus</title>
<style>
:root{color-scheme:dark;--paper:#f6ebcf;--gold:#efbb71;--quiet:#b5c9cd;--bg:#101a20;--rule:#3b4a4c}*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--paper);font:16px/1.5 system-ui,sans-serif}
main{max-width:1380px;margin:auto;padding:42px clamp(14px,4vw,76px) 48px}
header{display:grid;grid-template-columns:1fr 1fr;align-items:center;gap:6vw}
header img{width:100%;border-radius:50% 50% 2px 2px;border:1px solid #ac8953}
h1,h2{font:normal 4.5rem/1.08 Georgia,serif;margin:.2em 0;letter-spacing:-.03em}
h1{font-size:clamp(48px,6.9vw,102px)}h2{font-size:clamp(29px,4vw,44px)}p{margin:8px 0 26px;color:var(--quiet);max-width:60em}
small{color:var(--gold);text-transform:uppercase;letter-spacing:.21em;font-size:.76rem}
nav{position:sticky;top:0;background:var(--bg);padding:16px 0;border-top:1px solid var(--rule);border-bottom:1px solid var(--rule);display:flex;flex-wrap:wrap;gap:8px 26px;margin:34px 0 0;z-index:2}
a{color:var(--gold);text-underline-offset:.23em}a:hover{color:white}nav a{text-decoration:none}
section{scroll-margin-top:74px;margin-top:52px}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,240px),1fr));gap:20px 16px}
.grid a{display:grid;align-content:start;gap:4px;text-decoration:none;color:var(--paper)}
.grid img{width:100%;aspect-ratio:1;border:1px solid var(--rule);border-radius:3px;margin-bottom:4px}.grid a:hover img,.grid a:focus-visible img{border-color:var(--gold)}
.grid strong{font-weight:540}.grid span{font-size:.8rem;color:var(--quiet);font-variant-numeric:tabular-nums}
footer{padding-top:18px;border-top:1px solid var(--rule);margin-top:40px;font-size:.9rem;color:var(--quiet)}
dialog{padding:0;border:1px solid #6b614e;background:#162127;color:var(--paper);max-width:98vw;max-height:99vh}dialog::backdrop{background:#060b0ce8}
dialog img{display:block;width:min(94vw,82vh,1024px);max-height:82vh;object-fit:contain}
.bar{padding:10px;display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
button{font:inherit;color:var(--paper);background:transparent;border:1px solid #687577;border-radius:2px;cursor:pointer;padding:4px 12px}button:hover{border-color:var(--gold)}
@media(max-width:680px){main{padding-top:22px}header{grid-template-columns:1fr;gap:8px}nav{position:static}.grid{grid-template-columns:1fr 1fr;gap:14px 9px}section{margin-top:36px}.grid strong{font-size:.91rem}.grid span{font-size:.72rem}}
</style></head><body><main>
<header><div><small>Vigil &nbsp; / &nbsp; The sixth watch</small><h1>Sounder of the Bosporus</h1>
<p>With no harbour left to mark, the pilot measures the depth of the flooded nave. A lifted pennant opens the passage. The other oar drives the wake.</p>
<small>3.50 m &nbsp; · &nbsp; @TRI@ triangles &nbsp; · &nbsp; 14 actions</small></div>
<a href="port.png"><img src="port.png" alt="The pilot lifting his port blade to signal safe passage"></a></header>
<nav>@TOC@</nav>
@CARDS@
<footer>These 52 studio views were rendered in Blender from the same 3D model. Both turnarounds hold the pose still and move the camera. Right and left refer to the figure. Distances are in metres. Open a view and use the arrow keys to compare adjacent frames.<br>GLB @SHA@ · <a href="index.json">Camera and pose data</a></footer>
</main>
<dialog id="viewer"><img id="large" alt=""><div class="bar"><button id="prev" aria-label="Previous frame">←</button><span id="caption"></span><button id="next" aria-label="Next frame">→</button><button id="close">Close</button></div></dialog>
<script>
const items=Array.from(document.querySelectorAll('[data-id]')),viewer=document.getElementById('viewer'),large=document.getElementById('large');
let at=0;
function show(i){
 at=(i+items.length)%items.length;
 const cur=items[at];
 large.src=cur.href;large.alt=cur.querySelector('strong').textContent;
 document.getElementById('caption').textContent=(at+1)+' / '+items.length+'  ·  '+large.alt;
 if(!viewer.open)viewer.showModal();
}
items.forEach((el,i)=>el.addEventListener('click',e=>{if(e.metaKey||e.ctrlKey||e.shiftKey)return;e.preventDefault();show(i)}));
document.getElementById('prev').onclick=()=>show(at-1);
document.getElementById('next').onclick=()=>show(at+1);
document.getElementById('close').onclick=()=>viewer.close();
viewer.onkeydown=e=>{if(e.key==='ArrowLeft')show(at-1);if(e.key==='ArrowRight')show(at+1)};
</script></body></html>
"""

if __name__=='__main__':
    cards,report=verify()
    write_gallery(cards,report)
    print(len(cards),'views verified. Maximum Blender origin error',
          max(row['origin_error_mm'] for row in cards),'mm')
