"""Build editable, cooked PBR and VFX assets in one native editor session."""
from pathlib import Path
import runpy
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Tools"
for script in (root/"Nave"/"import_nave.py", root/"Effects"/"import_effects.py"):
    runpy.run_path(str(script), run_name="__main__")
unreal.log("VIGIL_ART_IMPORT_COMPLETE")
