# Claude handoff • A01

Place this directory at `Docs/Zones/MercysReach/LastCrossing/` in the active repository. Keep the original three zone files one level above. Treat this expansion as the authored A01 script and the parent JSON as the zone registry. Preserve the existing mission IDs and save compatibility. No production code, audio, models or Level Sequence assets are supplied.

## First implementation pass

Read the parent Zone Bible, check local changes and review existing RPG code. Run the included tests. Map the definitions below onto existing types through a versioned adapter. Keep unrelated sessions and project files intact. Start with the watch offer, live match, hold and three dock outcomes. Exercise the whole chain with placeholder bindings in a test instance before final camera work. Do not replace a working conversation system or create parallel save managers. Report naming collisions before changing existing IDs.

## Files and semantics

- Data/contract.json defines the namespace, entry, exits, timer nodes, expiry and persistent fields. Data/missions.json defines six ordered objectives, journal entries and rewards. Data/nodes.json contains the authoritative scene graph. Runtime key prefix MR_A01_ for local nodes and flags. Do not add the prefix twice to line or option IDs.
- Each node resolves an anchor, updates the objective and presents lines in array order. Filter line.when and edge.when by exact equality of all fields. Missing value equals the literal unset. Empty conditions always match. Gates never evaluate prose. The first visit to a dialogue may start a sequence. Scene skip applies its recap and leaves the player at the same available interaction with no automatic choice.
- Each edge has a stable ID, intent label, action, destination and assignments. Apply assignments once when the action succeeds. Route by destination. A transition leaving a mission commits its journal, completion ID and first-clear reward atomically. At END mark A01 complete and expose followOn. Preserve node and edge IDs rather than array indices. Action next can be continued from captions after required interaction. When only one movement route matches, activate that waypoint. Fire its transition upon arrival.
- Data/lines.json contains subtitle text, speaker key, conditions and source. Resolve speaker with Data/cast.json. Recording.csv is a derived voice sheet. No actual player name or classified information belongs in the approved advisory. For public or private distribution generate only the explicitly scripted air or wire lines. Do not send quest log strings to a radio text-to-speech service.
- Data/sequences.json contains 12 camera plans including variant C03 bindings. Shot times are seconds and lens suggestions are mm. Align the first cut with scene entry. Hold the last shot for longer performances. Bind cameras relative to the indicated prop. Data/anchors.json gives alternate set locations. Data/outcomes.json translates ramp into visible results.
- Data/evidence.json includes prop copy and placement. Spawn EV01 in stages, enabling its completed journal entry only after both welds are recorded. EV02–07 track required story interactions, with EV05 a private memory only. EV08–09 are optional reading. Data/ambient.json links supplemental triggers to line IDs. Resolve E01_wait and E02_wait as queue acknowledgments only. A01 does not complete public events.

## State ownership and timer

Start at offer with no flags. Use one authoritative clock. Clock selection occurs at desk. clock=timed grants 660 active seconds. clock=assist grants unlimited time and the same outcomes via stand-down. Only timerNodes consume time, during controllable play. Suspend in menus, dialogue, accessibility prompts, system loading, cutscenes and travel. Store integer remaining milliseconds in the engine and convert the text harness seconds at the boundary. Freeze world scheduling for participants during the incident. Reconcile the story clock at 18:00 in C03. No countdown during M001.

At zero in any active timer node, cancel the action, preserve hold=player if previously verified, otherwise set hold=june, then enter late. For a simultaneous completion and expiry use authoritative stamps. Only a completion strictly before expiry wins. Cancel callbacks on leaving active nodes. Accept one shore lock maximum. Missed alignment repeats on the same step. Do not reset the timer on retry. When a player walks out, persist the running state and suspend it for travel. No offline failure. A replay uses a separate transient record.

Keep clock, hold, ramp, priority, warningMode and dependent evidence scoped to A01. Mirror warningMode at M006.warningMode for the parent campaign. Keep A04.warning separate. Save completed IDs, grants, active node, line cursor, choices, remaining time, crew assignments, cue history and world object states before travel and immediately after irreversible choices. Use the current checkpoint on death. Re-enter through an accessible safe marker. Restore the selected variant without rerunning the impact. During a simultaneous zone event let scheduled contacts temporarily use a relief worker. In co-op use the host story, one party decision and a safe catch-up point for late joins.

## Text rehearsal

With Python 3.10+ from this directory run `python play.py --test` or `python play.py`. Windows can use `py -3 play.py --test`. Pick a number. Use 0 at an active timed step to force expiry. In this rehearsal no wall time elapses. It exercises scripted choices, not Unreal timing, camera behavior, pathfinding, audio or save I/O. Tests.txt records the generated graph audit. The scripts require no account, network or third-party dependencies.

## Engine acceptance

1. Enter via Kestrel Junction without flight. Defer and return. No timer drains. Check all viewer alternatives and no death on the shore. Test an old Canyon save.
2. Test all seven expiry positions and both sides of the deadline. Check runner attribution. Reach all three dock outcomes in both modes. Save during the final lock, reload twice and verify a single reward. Confirm C03 shows one intact ferry and a persistent dent.
3. Cross each dock result with food and record. Verify the clinic condition, correct groceries, readable times and no missing investigation. Confirm Felix is never in two places.
4. Exercise all interview variants, the wrong sleeve, both pilot locations, requesting a clip and accepting refusal. Confirm Longstrike remains friendly even near a patrol. Reload after returning the tool. No second tool.
5. Test the unsafe draft correction. On both channels check captions, radio, journal, signage and bystander lines for disclosure. Never play raw tape. Verify M006.warningMode affects only the relevant later checks.
6. Run the 24 combinations in Tests.txt in actual game builds before marking them accepted. Validate subtitle-only, no color, skip, no audio, mobility, reduced motion, pause, death, travel, reconnect and post-campaign replay. Ensure the delayed event queue releases Felix and Cal.
7. Capture gameplay at the dock, winch and KMRV. Record frame time, collision, unbound actors and the save diff. Keep imported, implemented, compiled and playtested statuses separate. No paid calls or asset purchases are needed for rehearsal.
