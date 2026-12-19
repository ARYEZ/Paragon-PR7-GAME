# Ajax | playable MetaHuman study 01

This is an isolated character experiment. Use a separate local UE 5.8 checkout on the larger project drive, with the existing Phase dependencies. Keep generated assets, wardrobe, private references, credentials and captures out of Git. Do not touch the active project, mission tests or main. An ordinary run must also work without Creator installed.

## Local art pass

1. In this test checkout only, verify the MetaHuman Creator Core Data installation, MetaHuman Character, IK Rig and Python Editor Script plugins. Preserve any unrelated editor session. If an Epic login, paid item or cloud consent is required, stop at that step and tell the owner locally. Do not send the private reference or a scan to any service.
2. Start with a clothed adult female MetaHuman Character, lean athletic build and realistic proportions. Use a local editable preset copy. Close its editor, select just that asset and run Tools/ajax_mh.py from the editor Python menu. This makes a new MHC_Ajax under /Game/PW/AjaxMH. Check the printed property list. The script duplicates the base and attempts iris and makeup edits. It cannot infer facial geometry from a drawing.
3. Sculpt a narrow oval face with high, angular cheekbones, a tapered jaw, straight nose and strong low brows. Keep the complexion pale with a cool undertone. Match the violet irises (#7A48FF), dense smoky eye sockets and asymmetric streaks beneath them. Add the long silver-lavender side sweep (#D9D6DE highlights and #7C7A85 shadows) with close braids on the opposite temple. Prioritize a clean silhouette from the gameplay camera. Preserve natural facial movement. No global ink filter.
4. Fit a dark layered top, fitted weathered black trousers, belt, gloves and heavy boots. The signature outer layer is a black hooded coat with quilted sleeves, a split distressed hem and a muted magenta compass on the back. Use only already available clothing. Record missing pieces as temporary substitutions. Check neutral, anger, vulnerable and smirk expressions, then shoulder lift, crouch and flight. Save the design locally.
5. Use a locally available rig and textures if ready. For a rigged character use Creator's UE Optimized Medium assembly or import ajax_mh in the editor Python console from Tools and call ajax_mh.assemble(). Follow the installed plugin examples for any API differences. Preserve existing outputs. Use a visual-only child Blueprint of the resulting assembled actor named BP_Ajax under /Game/PW/AjaxMH. Its skeletal body component must be named Body. Retain the assembled face, hair and clothing followers.

## Phase animation bridge

Create local IK Rigs for Phase_GDC and the assembled body. Align pelvis retarget roots and match the rest poses. Map spine, neck, head, clavicles, fingers, arms and legs. Preview idle, running, casting and flight in the IK Retargeter. Keep the original Phase montage and ability source. For the exact target skeleton create ABP_AjaxFromPhase in /Game/PW/AjaxMH. Its AnimGraph uses Retarget Pose From Mesh with the new retargeter, source set to the attached parent mesh, feeding Output Pose. Disable any competing body animation driver in the visual-only child. Keep the MetaHuman face post-process graph. There is no gameplay logic in these local assets.

## Acceptance

Build the Development Editor target. Launch the isolated project in game mode with -PWAjaxMH. Backslash compares Phase and Ajax. A missing dependency should leave Phase usable. With this flag hero persistence is disabled and the preview keeps the base skeleton. Run -PWAjaxMH -PWSelfTest separately to check the attachment and comparison. Also test a normal launch without the preview switch in the isolated checkout. The structural test cannot detect a frozen pose, detached hair, cloth clipping, misaligned sockets or a poor likeness.

Capture matched front, three-quarter, back and gameplay views locally. Compare movement, turning, a psychic cast, flight, foot sliding, face motion, hair and coat attachment and frame time. Confirm normal saves remain untouched. Report actual checks and substitutions. Do not treat wiring alone as a playable art pass.
