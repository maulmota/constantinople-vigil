# Constantinople: Vigil

## Movement

[The 100STYLE Dataset](https://www.ianxmason.com/100style/) by Ian Mason, [archived at Zenodo](https://doi.org/10.5281/zenodo.8127870), is used under the [Creative Commons Attribution 4.0 International licence](https://creativecommons.org/licenses/by/4.0/).

Ian Mason, Sebastian Starke and Taku Komura, *Real-Time Style Modelling of Human Locomotion via Feature-Wise Transformations and Local Motion Phases* (2022).

Vigil uses adapted 60 Hz human locomotion from the Neutral, BentKnees, Cat, Heavyset, DragRightLeg and Old recordings. The original game extracted and blended strides, remapped their direction and timing, recovered foot contacts, retargeted the movement to individual rigs, added weapon constraints and quantised the rotations. The Unreal version converts the skeletons and motion to Unreal coordinates and evaluates the adapted motion with individual equipment, hand constraints and floor contacts. Combat reactions and the creature attacks are original animation.

Please keep this attribution, the source and licence links, and the description of changes with copies of the adapted movement.

## People and equipment

Martim’s head and body were reshaped from the MakeHuman Community [MPFB base mesh](https://static.makehumancommunity.org/mpfb.html). The base mesh and its bundled assets were released under [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Eudokia and Thekla build on Martim’s topology, rig and textures. This edition adds Ragna, Niketas, Irene and Yusuf, with fitted gear and class-specific movement. Martim’s mattock, Eudokia’s crossbow and Thekla’s codex use hand-fitted grips, original weapon meshes and separate motions.

## Sound and music

The original digital instruments, room responses, effects and music were made for Vigil. This edition adds a native stereo mixer, changing music for the three naves and the boss encounters, new weapon and movement sounds, and spatial reflections. The Bellfounder, Sounder, Horologist and Keeper of Lost Names each have a distinct score and attack cues. The Keeper's hand-fitted bell snuffer sets the timing for the contact, the dying flame and the oil drops. The third matching blessing plays a short musical answer. The Alchemist’s two tanks change both the sound and the visible jet. No commercial recording or sample library is included.

## Software

The Windows game runs on Unreal Engine 5.9. The optional room service and art preparation tools are separate from the Windows game. They reuse the first version’s local installations of three.js, meshoptimizer and ws, distributed under their respective MIT licences.

Constantinople: Vigil uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.
