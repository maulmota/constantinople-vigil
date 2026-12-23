"""Create the weapon study using only local review images and check records."""
from hashlib import sha256
import argparse
from html import escape
from html.parser import HTMLParser
import json
import os
from pathlib import Path
import re

from bindings import HERE,PROJECT,STAGE
import atlas


REVIEW=STAGE/'Illumination'
CHECK=REVIEW/'Checks'

STYLE="""
:root{color-scheme:dark;--paper:#eddfbd;--text:#dbd3bf;--gold:#e1b571;--muted:#b6af9e;--border:#443c30;--ground:#141411}
*{box-sizing:border-box}
body{margin:0;background:var(--ground);color:var(--text);font:16px/1.55 system-ui,sans-serif}
main{margin:auto;padding:30px clamp(16px,5vw,70px) 80px;max-width:1344px}
header,nav,footer{display:flex;gap:13px 23px;justify-content:space-between;align-items:center;flex-wrap:wrap}
nav{justify-content:start}
header,footer{border-block:1px solid var(--border);padding:15px 0;font-size:.91rem}
a{color:var(--gold);text-underline-offset:4px}
h1,h2{font-family:Georgia,serif;font-weight:400;line-height:1.12;color:var(--paper);margin:.42em 0}
h1{font-size:clamp(39px,5.2vw,76px);letter-spacing:-.035em}
h2{font-size:clamp(27px,3.3vw,48px)}
h3,strong{font-size:.79rem;letter-spacing:.14em;color:var(--gold);text-transform:uppercase;font-weight:600}
p{color:var(--muted);max-width:83ch;margin:.78rem 0 1.55rem}
section{border-top:1px solid var(--border);padding-top:16px;margin:34px 0}
figure{margin:0;background:#1d1d19}img{width:100%;display:block}
figcaption{font-size:.91rem;line-height:1.38;padding:14px 16px;color:var(--text)}
.options{display:flex;align-items:center;flex-wrap:wrap;gap:9px;margin-top:12px;position:relative}
.options>input{width:1px;height:1px;position:absolute;opacity:0}
.options>label{padding:7px 16px;font-size:14px;cursor:pointer;background:#25251f;color:var(--paper);border:1px solid var(--border)}
.options>input:checked+label{background:var(--gold);color:#1b1812;border-color:var(--gold)}
.options>input:focus-visible+label{outline:2px solid var(--paper);outline-offset:3px}
.panel{display:none;width:100%;margin-top:8px}
.pair,.notes{display:grid;grid-template-columns:1fr 1fr;gap:16px}
.notes{grid-template-columns:1fr .74fr;gap:30px;align-items:start}
.notes .options{margin-top:0}
.verse{font:clamp(17px,1.43vw,20px)/1.56 Georgia,serif;color:var(--paper)}
aside{border-left:1px solid var(--border);padding-left:clamp(15px,2vw,32px)}
aside p{font:15px/1.65 system-ui,sans-serif;max-width:49ch}
summary{cursor:pointer;color:var(--gold)}
.maps{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-top:15px}
footer{font-size:14px}
@media(max-width:850px){.notes,.pair{grid-template-columns:1fr}.maps{grid-template-columns:1fr 1fr}aside{border-left:0;padding:0}
  main{padding-top:16px}h3{margin-top:0}aside p{max-width:70ch}.options>label{padding:6px 10px}section{margin:22px 0}}
"""


def load(p):
    return json.loads(p.read_text(encoding='utf8'))


def digest(p):
    return sha256(p.read_bytes()).hexdigest()


def figure(source,caption):
    return (f'<figure><a href="{source}"><img src="{source}" loading="lazy" alt="{escape(caption)}"></a>'
            f'<figcaption>{escape(caption)}</figcaption></figure>')


def choices(key,groups,rules):
    names=[]
    panels=[]
    for i,(name,body) in enumerate(groups):
        id_=key+str(i)
        current=' checked' if i==0 else ''
        names.append(f'<input type="radio" id="{id_}" name="{key}"{current}>'
                     f'<label for="{id_}">{escape(name)}</label>')
        panels.append(f'<div id="panel{id_}" class="panel">{body}</div>')
        rules.append(f'#{id_}:checked ~ #panel{id_} {{display:block}}')
    return '<div class="options">'+''.join(names+panels)+'</div>'


class LocalLinks(HTMLParser):
    def __init__(self,base):
        super().__init__()
        self.base=base
        self.count=0

    def handle_starttag(self,tag,attrs):
        for k,v in attrs:
            if k in ('href','src') and not v.startswith('#'):
                assert (self.base/v).is_file(),v
                self.count+=1


def write(file,html):
    def update(m):
        folder=REVIEW if m.group(2).startswith('Checks/') else HERE
        path=Path(os.path.relpath(folder/m.group(2),file.parent)).as_posix()
        return m.group(1)+path+'"'
    page=re.sub(r'((?:href|src)=")([^#"][^"]*)"',update,html)
    parser=LocalLinks(file.parent)
    parser.feed(page)
    parser.close()
    assert parser.count>=30
    file.write_text(page,encoding='utf8')
    print('Verified',parser.count,'files and links at',file)


def main(kit_root=None):
    receipts=atlas.audit(HERE)
    assert load(HERE/'atlas.json')==receipts
    binds=load(CHECK/'bindings.json')
    assert binds['textures']==receipts['sha256']
    book=load(CHECK/'codex.json')
    page=load(CHECK/'folios.json')
    for file,digest_ in book['captures'].items():
        assert digest(CHECK/file)==digest_
    for name,hash_ in page['inputs'].items():
        if name!='grips.json':
            assert book['inputs'][name]==hash_,name
    private=HERE==REVIEW
    kits=kit_root or (REVIEW.parent/'Arsenal/out' if private else PROJECT/'Tools/Arsenal/out')
    for folder,files in binds['kits'].items():
        for name,receipt in files.items():
            assert digest(kits/folder/name)==receipt['sha256']
    proof=page['panels']
    assert not proof['folioL']['inner_hidden'] and not proof['folioR']['inner_hidden']
    samples=sum(proof[k]['inner_samples'] for k in ('folioL','folioR'))
    rules=[STYLE]
    codex=choices('codex',[
        ('Open pages',figure('Checks/codex-open.png','Thekla’s codex · Reader’s side, all three fittings installed')),
        ('Outer boards',figure('Checks/codex-back.png','Back of the open codex · Two gilded suns and a bound handgrip'))],rules)
    arms=[]
    for s,label in (('right','Right side'),('left','Left side')):
        child=figure(f'Checks/martim_mattock-{s}.png','Martim · Chased bronze and a cut vine, 118 × 30 mm')
        child+=figure(f'Checks/toxotes_crossbow-{s}.png','Eudokia · Paired gilt swallows on lapis, 210 × 44 mm')
        arms.append((label,'<div class="pair">'+child+'</div>'))
    metal=choices('arms',arms,rules)
    fixtures=choices('state',[(mode.title(),figure('Checks/materials-'+mode+'.png',
        'Curved test leaves, cover and four strips under the '+mode+' lighting setup'))
        for mode in ('gilded','drowned','burning')],rules)
    maps=''.join(figure(k+'.png',caption) for k,caption in (
        ('albedo','Pigment · sRGB'),('normal','OpenGL tangent normals'),('orm','Occlusion, roughness, metal'),
        ('emissive','Light · sRGB')))
    hinge=''
    if (CHECK/'hinges.json').is_file():
        report=load(CHECK/'hinges.json')
        f=kits/'kandelaptes_codex/clips.glb'
        if f.is_file() and digest(f)==report['clip_sha256']:
            hinge=f'<a href="Checks/hinges.json">{report["poses"]:,} hinge samples</a>'
    css='\n'.join(rules)
    html=f"""<!doctype html><html lang="en"><meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>Vigil · Illuminated arms</title><style>{css}</style>
    <main><header><strong>Vigil &nbsp; / &nbsp; Workshop</strong>
    <nav><a href="#codex">Codex</a><a href="#plates">Inlays</a><a href="#light">Material tests</a></nav></header>
    <h1>Illuminated arms</h1>
    <p>A striped sail crosses the water at night. On the facing page, five glass points gather around an oil lamp.
    The same gold and blue work reappears on Martim’s mattock and Eudokia’s crossbow.</p>
    <section id="codex"><h2>Thekla’s book of glass</h2>
    <div class="notes"><div>{codex}</div>
    <aside><h3>The two shores</h3>
    <div class="verse" lang="grc">Φυλάσσομεν τὸ φῶς τῆς πόλεως.<br>Δύο ἀκταί, μία θάλασσα.</div>
    <p>We guard the city’s light. Two shores, one sea. The city glows in the water. Each lamp bears a name.
    No one stays alone in the night. Dawn will come again.</p>
    <h3>Five rays</h3>
    <div class="verse" lang="grc">Πέντε ἀκτῖνες, μία φλόξ.<br>Ἡ ὕαλος τὸ φῶς φυλάσσει.</div>
    <p>Five rays, one flame. The glass guards the light. The hand writes in the air.
    Light rises out of the fire. The night passes.</p>
    <p>These original verses echo the vigil and Thekla’s five returning glass shards.
    The book was assembled from the fitted meshes in the neutral hand pose for this inspection.</p></aside></div></section>
    <section id="plates"><h2>Reading both sides</h2>
    <p>The mattock carries <span lang="grc">ΙΣΧΥΣ</span>, meaning strength.
    Turn to the opposite face to check the inscription and the mirrored setting of Eudokia’s birds.
    These close views isolate the two primary parts.</p>{metal}</section>
    <section id="light"><h2>Gold, glass and olive wood</h2>
    <p>Compare the same page sizes, cover art, two engraved plates, hammered steel and warm olive stock under
    all three arena lighting setups. These test mounts use the maps at their intended proportions.
    The images above show the fitted models. Select a picture for its full-size PNG.</p>{fixtures}
    <details><summary>Four texture channels</summary><div class="maps">{maps}</div>
    <p>Each 1,024 × 1,024 texture has seven regions. Five pixels of edge colour protect each UV boundary.
    A 196 × 270 mm folio occupies a square in the atlas and regains its original proportions on the book.</p></details></section>
    <p>Offline Blender Cycles studies use Vigil’s original HDR panoramas. Material response and exposure can differ in Unreal.
    All {samples:,} tested interior points on the book were clear of the hinged glass and fittings in its neutral pose.
    The cover’s carrying handle crosses part of the gilt rays, leaving the two central stones exposed.</p>
    <footer><a href="atlas.json">Texture record</a><a href="Checks/bindings.json">Weapon bindings</a>
    <a href="Checks/folios.json">Page visibility</a>{hinge}<a href="Checks/codex.json">Fitted book</a></footer>
    </main></html>"""
    write(REVIEW/'index.html',html)
    if not private:
        write(HERE/'gallery.html',html)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--root',type=Path,help='Read the assembled kits from a separate folder')
    main(ap.parse_args().root)
