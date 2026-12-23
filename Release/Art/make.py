"""Make the installer's icon and pictures from the game's own art.
Run: F:\\constantinople\\.venv\\Scripts\\python.exe -B Release\\Art\\make.py"""
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
ART = HERE.parents[1] / "Content" / "Interface"

# The lamp seal is the first of the class medallions.
seal = Image.open(ART / "Seals.png").convert("RGBA").crop((0, 0, 212, 212))
seal = seal.crop(seal.getbbox())
side = max(seal.size)
square = Image.new("RGBA", (side, side))
square.paste(seal, ((side - seal.width) // 2, (side - seal.height) // 2))
sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
frames = [square.resize((n, n), Image.LANCZOS) for n in sizes]
frames[-1].save(HERE / "Vigil.ico", sizes=[(n, n) for n in sizes], append_images=frames[:-1])
square.resize((174, 174), Image.LANCZOS).save(HERE / "Seal.png")

# Martim before the apse, at the 164:314 shape of the wizard's side panel.
art = Image.open(ART / "key-art.jpg").convert("RGB")
width = round(art.height * 164 / 314)
left = 205
art.crop((left, 0, left + width, art.height)).resize((492, 942), Image.LANCZOS).save(HERE / "Side.png")
