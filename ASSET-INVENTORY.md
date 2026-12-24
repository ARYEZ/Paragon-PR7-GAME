# Blacksite Omega V5 | Local asset checklist

This is the dependency list for #27, not a complete Fab ownership list. The private V5 launcher's Modules.txt contains the exact 41 preflight package paths. Verify the local installation on each machine.

| Local content | Role |
| --- | --- |
| SciFiRoomsCorridors | Wall modules, structural pillars, lights, furniture and working panel decal |
| UndergroundSciFi | Bunker panels, four industrial finishes, fan hardware, furnishings, wire runs and holograms |
| PW/Props | Pipes, cabinets and devices |
| InfinityBladeEffects | Vent steam and light dust |
| ParagonPhase | Phase skeleton and animation dependencies for the Ajax preview |
| Private preview kit | Ajax import, generated psychic materials, recording tools and timed stereo audio |

The 41 paths cover 32 environment meshes, four finishes, three utility meshes and two particle systems. Phase and generated preview assets have separate setup checks. V4.1 reported a shader failure for M_PanelDecals02. V5 avoids the known affected modules. Report any recurrence with the slot and shader platform.

Check the actual Unreal log for missing dependencies and shader failures. A file on disk does not guarantee a usable material. Record oversized skipped utilities separately from missing packages. Keep paid content, exported models and generated binaries out of Git.
