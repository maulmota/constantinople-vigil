"""Find the working and promoted Sounder GLBs without touching either one."""
from pathlib import Path
import os

HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Monsters/studio.py').exists())
STAGE=PROJECT/'Saved/Next/Sounder'
REVIEW=STAGE/'Mask'


def asset(study=False):
    if study:
        return STAGE/'Proof/Study/sounder/model.glb'
    if HERE==REVIEW or os.environ.get('VIGIL_CHECK_STAGED_SOUNDER')=='1':
        return STAGE/'Model/sounder/model.glb'
    return PROJECT/'Tools/Foundry/Models/sounder/model.glb'
