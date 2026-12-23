"""Build a portable, script-free comparison of the pilot and the exported encounter."""
from html import escape
from html.parser import HTMLParser
import os
import re
from pathlib import Path
from audit import main as audit
from paths import REVIEW,HERE


STYLE="""
:root {color-scheme: dark; --ink: #efe7d3; --soft: #b3b8b7; --brass: #e5bd76; --line: #2e4148; --panel: #12232b}
* { box-sizing:border-box } body {background:#091319; color:var(--ink); margin:auto; max-width:1280px;
 padding:34px clamp(18px,4.5vw,75px) 80px; font:16px/1.58 system-ui,sans-serif}
a {color:var(--brass);text-underline-offset:4px}
h1,h2,figcaption {font-family:Georgia,serif;font-weight:400;line-height:1.13;margin:0}
h1{font-size:clamp(36px,5.3vw,74px);letter-spacing:-.03em}
h2{font-size:clamp(28px,3.2vw,44px)}
h3,.kicker{font-size:12px;text-transform:uppercase;letter-spacing:.18em;color:var(--brass)}
section,footer {border-top:1px solid var(--line);margin-top:34px;padding-top:28px}
p {max-width:82ch;margin:16px 0 22px;color:var(--soft)}
strong {color:var(--ink)}
img {width:100%;display:block}
figure {margin:0;min-width:0;background:#0e161b}
figcaption {padding:15px 18px;background:var(--panel);font-size:20px}
.angles {max-width:890px;margin:auto}
.choice {margin:.9rem 0 0;display:flex;flex-wrap:wrap;gap:8px;position:relative}
.choice>input {position:absolute;opacity:0;width:1px;height:1px}
.choice>label {cursor:pointer;padding:6px 15px;color:#d4d6d4;border:1px solid #45555c;
 background:#112128;border-radius:2px;font-size:14px}
.choice>input:focus-visible + label {outline:2px solid #fff;outline-offset:3px}
.choice>input:checked + label {background:var(--brass);border-color:var(--brass);color:#17232a}
.pair,.trio,.banner {display:none;gap:12px;width:100%;margin-top:11px;align-items:end}
.pair{grid-template-columns:repeat(2,1fr)}
.pair img{height:auto;object-fit:contain;aspect-ratio:4/5}
.trio {grid-template-columns:repeat(3,1fr)}
.banner {grid-template-columns:1fr}
.metrics {display:grid;grid-template-columns:1fr 1fr;align-items:start;gap:28px}
table {border-collapse:collapse;width:100%;font:14px/1.5 system-ui;font-variant-numeric:tabular-nums}
th,td {padding:.62rem .5rem;text-align:right;border-bottom:1px solid var(--line)}
th:first-child,td:first-child {text-align:left}
th {font-weight:600;color:var(--brass)}
summary{cursor:pointer;color:var(--brass)}
code {overflow-wrap:anywhere;white-space:normal;font-size:13px;color:var(--soft)}
small {color:var(--soft)}
nav {display:flex;gap:22px;flex-wrap:wrap;font-size:14px}
@media(max-width:680px){.trio,.metrics{grid-template-columns:1fr} figcaption{font-size:16px;padding:10px}
 .choice>label{padding:5px 9px;font-size:13px}.pair{gap:6px}body{font-size:15px}.trio{gap:16px}}
"""


def figure(src,label):
    caption=escape(label)
    return (f'<figure><a href="{src}"><img loading="lazy" src="{src}" alt="{caption}"></a>'
            f'<figcaption>{caption}</figcaption></figure>')


def switch(section,options,mode):
    global STYLE
    labels=[]
    views=[]
    for i,(label,images) in enumerate(options):
        ident=f'{section}{i}'
        on=' checked' if i==0 else ''
        labels.append(f'<input type="radio" name="{section}" id="{ident}"{on}>'
                      f'<label for="{ident}">{escape(label)}</label>')
        views.append(f'<div id="group{ident}" class="{mode}">{images}</div>')
        STYLE+=f'#{ident}:checked ~ #group{ident} {{display:grid}}\n'
    return '<div class="choice">'+''.join(labels+views)+'</div>'


class Links(HTMLParser):
    def __init__(self,base):
        super().__init__()
        self.base=base
        self.links=0

    def handle_starttag(self,tag,attrs):
        for key,value in attrs:
            if key in ('href','src') and not value.startswith('#'):
                assert (self.base/value).is_file(),value
                self.links+=1


def publish(path,body):
    prefix=Path(os.path.relpath(REVIEW,path.parent)).as_posix()
    if prefix!='.':
        body=re.sub(r'((?:src|href)=")(?!#)',lambda m:m.group(1)+prefix+'/',body)
    parser=Links(path.parent)
    parser.feed(body)
    parser.close()
    assert parser.links>=56
    path.write_text(body,encoding='utf8')
    print('Verified',parser.links,'local links from',path)


def build():
    report=audit(True)
    states=['gilded','drowned','burning']
    views=[]
    for s in states:
        path=f'Checks/Lights/sounder_port-42-nave-{s}-0.png'
        views.append((s.title(),figure(path,'Rising port oar, 0.70 s')))
    main_view=switch('nave',views,'banner')
    matches=[]
    for angle,label in ((0,'Front'),(45,'Right 45°'),(90,'Right profile'),(-45,'Left 45°'),(-90,'Left profile')):
        source=report['angles'][str(angle)]['reference']
        matches.append((label,figure('Reference/'+source,'Generated carving reference')+
                        figure(f'Checks/Head/gilded-{angle}.png','Skinned 3D pilot')))
    pairs=switch('head',matches,'pair')
    clips=[]
    for clip,angle,tick,label in (
        ('sounder_port',0,18,'First signal'),('sounder_starboard',0,75,'Opposite strike'),
        ('idle',24,56,'Quiet water'),('sounder_breaker',-25,84,'Breaker'),('sounder_scull',125,79,'Scull')):
        group=''.join(figure(f'Checks/Lights/{clip}-{tick}-actor-{s}-{angle}.png',s.title()) for s in states)
        clips.append((label,group))
    cast=switch('pose',clips,'trio')
    values=report['signals']['minimum']
    rows=''
    for name,label in (('blade_tip_above_other','Raised oar tip'),('blade_centre_above_other','Raised oar centre'),
                       ('signal_above_other','Raised pennant'),('signal_outboard','Outward reach')):
        score=values['safe_'+name+'_px']
        rows+=f'<tr><td>{label}</td><td>{score["value_px"]:.2f} px</td><td>{score["tick"]/60:.2f} s</td></tr>'
    areas=''
    n=0
    for distance,reading in report['eyes'].items():
        n+=reading['samples']
        areas+=f'<tr><td><a href="eyes-{distance}m.json">{distance} m</a></td>'
        for key in ('gate_front_px2','gate_all_px2','minimum_eye_area_px2'):
            areas+=f'<td>{reading[key]:.2f}</td>'
        areas+='</tr>'
    heading='Sounder of the Bosporus'
    body=f"""<!doctype html><html lang="en"><meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>{heading} · Vigil</title><style>{STYLE}</style>
    <header><h3>Vigil &nbsp; / &nbsp; Watch VI &nbsp; / &nbsp; Figurehead study</h3>
    <h1>{heading}</h1>
    <p>The pilot shows the way through the wave. A forked ivory pennant opens above the raised blade.
    On the other side, the furled cloth points down as the broad face of the oar bites the water.</p>
    <nav><a href="#carving">Carving</a><a href="#light">Motion and light</a>
    <a href="#numbers">Visibility</a><a href="Reference/index.html">Reference archive</a></nav>
    {main_view}</header>
    <section id="carving"><h2>Under the waxed hood</h2>
    <p>Find the caged lens on the pilot’s right temple and the three repairs on his left.
    The carved brow, almond eyes and split beard keep the same silhouette through the turn.
    Narrow bands of ochre pick out the edge of the indigo cloth against the nearly black tar.</p>
    <div class="angles">{pairs}</div>
    <p>The left views establish the design. The right views show the mesh bound to the head joint.
    Its {report['head']['head_triangles']:,} triangles span 61.3 cm across the hood and 73.8 cm from hood base to crown.
    Select any image to inspect the original.</p></section>
    <section id="light"><h2>Reading the pennant</h2>
    <p>Compare the pilot at the first tell, in a strike from the opposite side, and from the rear.
    In the first view, the open passage is on the viewer’s right. At the opposite strike it moves to the viewer’s left.</p>
    {cast}</section>
    <section id="numbers"><h2>Visibility at 1080p</h2>
    <p>The lock-on camera is settled over level ground. Each measurement uses a 56° vertical field of view,
    a range of 4, 8 or 12 metres and a bearing of 0° or ±25°. All camera checks use the exported rig.</p>
    <div class="metrics"><div><h3>Smallest screen separation</h3>
    <table><thead><tr><th>Point</th><th>Minimum</th><th>Time</th></tr></thead><tbody>{rows}</tbody></table>
    <p><a href="signals.json">{report['signals']['cases']:,} projected samples</a> cover 60 Hz steps from the first tell through contact in four gate attacks.
    Separation measures height above the opposite side. Outward reach measures horizontal distance from the hinge.</p></div>
    <div><h3>Minimum visible eye area in px²</h3>
    <table><thead><tr><th>Range</th><th>Gate, front</th><th>Gate, all</th><th>All poses</th></tr></thead><tbody>{areas}</tbody></table>
    <p>Both eyes were exposed in {n:,} sampled camera views. At 12 m a stagger can reduce a single eye to just over one square pixel.
    The pennant and moving blade carry the cue at that distance.</p></div></div></section>
    <footer><details><summary>Review method and model record</summary>
    <p>Blender Cycles renders use the game’s three lighting panoramas and a translation of the Unreal lights.
    The opening frame includes a shadow receiver. Water effects, HUD, player occlusion, camera shake and Unreal post-processing are outside these tests.
    Eye area is projected from visible triangles with rays against the full moving rig. It measures exposure before shading and antialiasing.</p>
    <p><a href="casting.json">Mesh and material verification</a> · <a href="headcheck.json">Head measurements</a></p>
    <small>Exported GLB SHA-256</small><br><code>{report['model_sha256']}</code>
    </details></footer></html>"""
    publish(REVIEW/'index.html',body)
    if HERE!=REVIEW:
        publish(HERE/'gallery.html',body)


if __name__=='__main__':
    build()
