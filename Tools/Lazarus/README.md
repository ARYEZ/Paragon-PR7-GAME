# The Lazarus Institute · first environment preview

Run only in a fresh, isolated Windows checkout at the exact review commit. Wait until the PC and Unreal are free. Keep the current game, saves and character work untouched. Use a separate Content root and separate generated folders. Make only the already installed pack directories available as individual local links, including their dependencies. Do not link the entire project or Content folder. Never save changes to the linked packs. Keep all generated files, recordings and asset lists local.

## Prepare once

You need Git, Windows PowerShell 5.1 or later, UE 5.8 with editor Python support and its build toolchain, the private Lazarus01-UE58.zip and the game's normal player dependencies. The preview uses UndergroundSciFi, PolyPixel Downtown, Infinity Blade Effects and compatible Sicka Environment Pack 2 pieces. Leave the ZIP compressed. In PowerShell at the preview project root run the following, selecting the local archive when prompted. Supply -EngineRoot if Unreal is installed elsewhere.

    $kit = Read-Host 'Full path to the Lazarus ZIP without quotation marks'
    .\Tools\Lazarus\Preview.ps1 -Mode Prepare -Kit $kit

The helper verifies the archive, expands only the private kit into Saved, builds the editor target and runs the importer. Wait for the editor to exit. The importer creates a separate PWLazarus01 folder, 24 materials, 27 texture maps and four looping sounds. It never imports the marketplace packs. Review the private LocalCandidates.txt before play. The first compatible mesh for each category wins. Remove unsuitable rows locally. Report missing dependencies or an empty compatible set. Never substitute generic props for a passing test.

## Check and explore

    .\Tools\Lazarus\Preview.ps1 -Mode Check
    .\Tools\Lazarus\Preview.ps1 -Mode Play

Read the self-test report. It checks the entrance, nine floor points, disabled hero saves, geometry, prop placements, effects and audio. Play uses the branch's normal player. Walk with WASD, look with the mouse, press Home to return to Admissions and Alt+F4 to exit. This standalone preview has no mission logic. Check both directions around the tree and both cross-connections. Inspect all 11 thresholds, the repeated Room 17 doors, the floating bed, reflections, cool spill in the lab, steam and the four ambience transitions. Check the native prop materials, floor contact and collision by eye. Missing content can still leave a walkable scene. A partial scene fails acceptance.

## One private recording after acceptance

When free, use the same passed revision with its prepared local dependencies. Do not repeat an existing recording. Keep the review checkout and the live session intact. Require local FFmpeg with libx264. FFprobe adds structured validation. The recorder streams frames without a raw video file, checks the timed stereo mix, and writes to a new folder in Videos. Allow at least 3 GB on that drive. Supply -UnrealEditor if necessary.

    .\Tools\Lazarus\Record.ps1 -ProjectFile .\ParagonWorld.uproject

Leave the Unreal window visible. Check all nine chapters by eye and ear, including visible pack geometry, normal colour, no clipping or missing materials, sound and the final frame. The stream checks target 3840×2160 SDR at 30 fps, 5,400 frames, 180 seconds, nine chapters and stereo. Audio is the environment's timed mix. Only report verified capture after visual review. Tell the owner locally where to find it. Never upload media or raw logs.
