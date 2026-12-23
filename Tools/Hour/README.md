# The Horologist

The keeper of noon is an original optional Watch IX boss. A worn ivory face carries one trapped tooth. The blue glass drop hangs below a brass armillary. Its pierced hour marks, gilt seams, dark enamel and three eight-petal shutters echo the fittings of the nave. Gold marks rubbed edges, green tarnish pools in the casting and the bright edge on the folding gnomon carries the sweep across the floor.

## Build the actor

Run the following in PowerShell from Builds/Unreal. Use Python 3.10 with NumPy 1.26.0, SciPy 1.15.3 and Pillow 10.3.0 for a byte match. The commands use the existing project environment. The generator needs Model, Mask/face.py, Mask/finish.py and Tools/Monsters/studio.py. The checks also read Tools/Arsenal/rigio.py.

~~~powershell
$Python = 'F:\constantinople\.venv\Scripts\python.exe'
$env:OPENBLAS_NUM_THREADS = '1'
& $Python -B .\Tools\Hour\Model\horologist.py
& $Python -B .\Tools\Hour\Model\measure.py
& $Python -B .\Tools\Hour\Model\rebuild.py
~~~

The first command writes the paired **Models/horologist/model.glb** and **model.json** under Tools/Hour. The actor preparation step consumes both. Keep them together. The second samples the serialized motion at each key and midpoint. The third builds in fresh scratch space and checks that both files match exactly. Neither test invokes Unreal. For an additional mesh contact test, run **Model/clearance.py** with the same interpreter and the optional embreex module. Reports go to Saved/Next/Hour/Model/QA.

| Release input | SHA-256 |
| --- | --- |
| model.glb | 859107d6a58e1a600583a9c40bf8f3ff92f9c161a7d30da2806c44e1b2aec7a6 |
| model.json | 48e1b06e4a27b8450cdaf2012084ecddf0354ebaa758b33bd01e3ac8e7c28f31 |

## Preserve the read

The 4.42 m actor has 118,990 triangles, 55 rigid joints, 17 clips and 13 materials. Local axes use metres, +Y up and +Z forward. Each hand shares its grip frame with its crank. The forearms solve back to the shoulders. The paired opener ends exactly where the return begins. During the 28 active sweep samples the point travels between −78° and +78° at 3.50 m reach. The sliding carrier keeps the folded steel inside 1.16 m through walking and kneeling.

Use **tooth** for the ratchet impact and **caughtTooth** for the mouth detail. At noon the dial indexes 30° in 48 ticks. Three rosettes turn away at ticks 88, 128 and 168. The mask bracket withdraws during the eclipse, the hoops close edge-on and the sun passes behind the moon at tick 60. Keep the blue drop on the lane opposite the mask.

## Inspect the export

Use the shared CPU Blender queue from the same directory. Replace *body* with *head*, *shutters*, *detail*, *combat*, *celestial*, *travel* or *lock* for the other studies. The lock group uses the settled melee camera on a studio floor. Actual arena lighting and gameplay checks belong to the native integration pass.

~~~powershell
$Node = '..\Threejs\node_modules\node\bin\node.exe'
& $Node ..\Threejs\tools\blender.mjs .\Tools\Hour\Model\proof.py -- --revision Inspection --size 840 --samples 8 body
~~~

Each PNG in Saved/Next/Hour/Model/Proof/Inspection has a JSON sidecar recording the model hash, camera, evaluated joints, floor and framing.
