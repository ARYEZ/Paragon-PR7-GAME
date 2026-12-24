# Indoor mission integration

## Isolated test

Review the PR diff and verify the commit before building. Use a separate checkout and build output. Keep main, installed packs and the current editor session intact. Check disk space first. Reuse installed content through the approved preview launcher when available. Never delete through a junction or duplicate the full Content tree.

V5 uses /Engine/Maps/Entry with PWFractureMode and the existing -PWBlacksiteV4 switch. Confirm the V5 assembly message. Test Ajax with preview flags only. Use the private kit for generated Ajax assets and automatic recording. If unavailable, report which checks are blocked.

## Verification

- Record the tested SHA and UE version. Run the project's documented self-test with -PWSelfTest when feasible. Inspect its actual report.
- Check V5 fitout against 11 passage frames, 720 deck and ceiling panels, eight ceiling fans, 12 ambient emitters, four finishes, zero omitted planned props and 24 moves. Placement counters alone cannot prove visual success.
- Check the spawn point, movement, flight, collision, doors, return loop and Home reset. Confirm the preview powers, endurance and recharge behavior stay isolated.
- Compare the current indoor mission entry point, player state, objective hooks, enemy spawns, AI navigation, exit and save handling with the preview. Identify actual classes or functions where possible.
- Separate preview defects from integration work. This exploration build does not implement a complete mission. Do not mark unimplemented enemies or objectives as tested.
- If recording, verify picture, duration, audio and camera clearance. V5 uses a timed environmental mix. Keep recordings local.
