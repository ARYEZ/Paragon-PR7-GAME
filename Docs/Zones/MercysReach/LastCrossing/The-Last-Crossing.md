# The Last Crossing

**PARAGON WORLD   /   MERCY’S REACH   /   THORNWIND CANYON**

Production Bible • A01 • English master • v1.0 • Contains all branch spoilers

> “I put that patch on her myself. Once.”

At 5:49 PM a ferry hits the landing. The same boat is still boarding on the far shore. June has eleven minutes to keep that boat there. By the time the shift ends, she has a much harder job. She has to decide who can be trusted with the truth.

**Reading order**   Start with the six mission scripts. Camera and sound cues follow each script. Lines labeled with conditions are alternatives. The final sections contain recording, ambient, prop, state and acceptance notes. Search by mission ID, line key or node name to jump between this book and Data/.

**Editorial boundary**   This script expands Zone Bible v1.0. All dialogue, prop copy and blocking are proposed fiction. Physical placement uses relative anchors. Keep internal travel key Canyon. New locations, cast assets and engine bindings need confirmation in the current checkout.

## Director’s brief

Begin with the small indignity of trying to leave a job that never ends. Play the impact straight. Place impossible information in ordinary frames. Never give the audience a villain cutaway. The only supernatural image is an empty working boat someone could swear they saw ten minutes ago.

The first half tests what the hero does with two hands and one tug. The second half tests what the hero does with information about a person under pressure. The hero earns the closing clue by respecting a boundary. Finish on an ordinary piece of paper.

**Canon lock**   HORIZON materializes a possible outcome for up to eleven minutes. It can leave a dent. It cannot reverse a death. The simulated ferry is empty. Everyone on the actual ferry remains safe. The next arrival is scheduled for 18:00. Yesterday’s different anomaly occurred during the breakfast run. Its witness knows nothing certain about the machine. Reserve Gabriel’s nightly simulations and the contractor reveal for later arcs.

| Mission | Starts with | Minutes | Player question |
|---|---|---|---|
| M001 · Crooked Patch | June Vale | 6–9 | Compare the wreck with the live ferry. |
| M002 · Eleven Minutes | Felix Park | 5–12 | Stop the launch. Decide where Felix can help. |
| M003 · Ice Receipt | Cal Ortiz | 6–9 | Identify a delivery that never happened. |
| M004 · Two Coffees | Bea Franklin | 6–8 | Learn who saw the earlier crossing. |
| M005 · The Borrowed Ratchet | June Vale | 7–10 | Return a tool and hear the pilot’s account. |
| M006 · Keep My Name Out | Dev Mercer | 5–8 | Warn the valley without exposing the witness. |

**Cast direction**   Use the hero’s current costume and default to AJAX. Deliver the dialogue as people trading information while doing jobs. Keep local speech contemporary. No simulated ethnic accent. Never use affiliation as a cue for civilian hostility. Longstrike is an off-duty witness throughout A01.

| Key | Performer | Direction | Blocking |
|---|---|---|---|
| P / PLAYER | Player hero • AJAX default | Curious, quick, observant. Let other people finish. No assumed power set. | Keep face free for custom avatars. Indicate objects with open palm. |
| J / N001 | June Vale | Warm gravel, exact orders. The speech is funny until the last scene. Half a beat before Once. | Work jacket, scratched watch. Cover radio with palm for family business. |
| F / N008 | Felix Park | Clipped tug traffic, easy diner humor. The first silence is fear. | Reflective bib, taped radio. An empty hand demonstrates distance. |
| C / N002 | Cal Ortiz | Always half a syllable ahead. Sing the bad line with absolute conviction. | Grease pencil, patched thermal vest. Move a tray while thinking. |
| B / N005 | Bea Franklin | Choose who gets to hear each word. Keep drying a cup during the strangest story. | Rolled sleeves, marker tucked into apron. Look at Felix before admitting fear. |
| L / W09 | Longstrike | Economical and tired. Speak to the winch until the audience earns eye contact. No stylized accent. | Work gloves, torn cuff, patrol gear at rest. Holster weapon, disable patrol hostility during scene. |
| D / N003 | Dev Mercer | Conversational off air. On mic, open vowels and slow down. Make the correction generous. | Station headphones on one ear, pencil balanced over console. |

## Staging the six missions

Stage on a safe circuit from dispatch to the shore, the ice plant, the diner and KMRV. No mandatory combat, jumping, swimming, strength or flight. At the landing provide a duplicate monitor at standing or seated height. Keep the damaged hull out of the playable path. Any pathfinding failure routes the conversation to the listed fallback with unchanged IDs.

**Input convention**   The spoken hero lines are P. Options are silent intent labels. The next node carries the response. An inspect or travel edge commits on its completed world interaction, never on highlighting the option. A wrong answer returns a short, playable correction. One-edge transitions marked next advance after the indicated cue or interaction. Flags listed on an edge are written together on successful transition.

## M001  /  Crooked Patch

**Last Ferry  ·  June Vale  ·  6–9 min  ·  Requires Start**

Compare the wreck with the live ferry.

Before acceptance, June can be interrupted and returned to. Offer the watch on a dedicated evening instance or use a narrated wait to 17:49. Never strand a daytime arrival. During the reveal hold the story clock at 17:49. Match the third rivet with audio description, a high-contrast still or the live camera. No pixel hunting.

### offer  /  Booth  ·  Talk

*Meet June before the evening crossing.*

**June Vale** “And in closing, I’d like to thank the board for seventeen years of…” No. Twenty-three. Lord, that’s worse.  `MR_offer_01`

**Player hero • AJAX default** Are you leaving?  `MR_offer_02`

**June Vale** I’m practicing. Every time I get to the end somebody needs a boat.  `MR_offer_03`

**June Vale** Want to earn the ride back? My lookout’s stuck behind a roadblock. Stand here for the six o’clock.  `MR_offer_04`

- I’ve got the watch. → **impact**
- Give me a minute. → **later**

### later  /  Booth  ·  Talk

*Return when ready. No clock is running.*

**June Vale** Take two. Coffee’s better if you walk past the first pot.  `MR_later_01`

- Ready for the six o’clock. → **impact**

### impact  /  Booth  ·  Scene  ·  C01

*Watch the empty ferry hit the landing.*

**June Vale** Get back from the glass!  `MR_impact_01`

**Felix Park** Last Ferry, tug Four. I can see the whole deck. Nobody at the wheel.  `MR_impact_02`

**June Vale** Felix, look across.  `MR_impact_03`

**Felix Park** I am looking across.  `MR_impact_04`

**June Vale** Further left.  `MR_impact_05`

**Felix Park** …That’s her. She’s still tied up over there.  `MR_impact_06`

- Take the field viewer. → **near**

### near  /  Dock  ·  Inspect

*Record the weld on the empty hull from behind the rail.*

**June Vale** Starboard bow. Follow the plate down to the water. See that little kick at the end?  `MR_near_01`

**Player hero • AJAX default** Like a fishhook.  `MR_near_02`

**June Vale** That’s where I sneezed. Go ahead. Laugh.  `MR_near_03`

- Focus on the hook below the third rivet. → **far**  ·  nearWeld = yes
- Ask June to mark it on the monitor. → **nearHelp**

### nearHelp  /  Booth  ·  Talk

*Use June’s high-contrast still.*

**June Vale** Third rivet. I’ll put my thumb under it. There.  `MR_nearHelp_01`

- Save the annotated image. → **far**  ·  nearWeld = yes

### far  /  Booth  ·  Compare

*Match a feature on the live feed.*

**June Vale** I’ll swing the camera to the other bank. Ask the deckhand for a wave.  `MR_far_01`

**Player hero • AJAX default** Yellow coat, can you wave at dispatch?  `MR_far_02`

**Felix Park** There. Both hands. Kid’s a natural.  `MR_far_03`

- The hook under rivet three. → **match**  ·  liveWeld = yes
- The painted number on the cabin. → **paint**
- Ask for a tactile description. → **describe**

### paint  /  Booth  ·  Talk

*Find a detail that paint cannot explain.*

**June Vale** We’ve had three boats with that number. Go lower. Try the hull.  `MR_paint_01`

- Align the hooks under the third rivets. → **match**  ·  liveWeld = yes

### describe  /  Booth  ·  Talk

*Compare the two repair descriptions.*

**June Vale** Three rivets in a row. The seam drops a finger’s width, turns up sharp. Same place on both.  `MR_describe_01`

- Confirm the matching seam. → **match**  ·  liveWeld = yes

### match  /  Booth  ·  Scene  ·  C02

*Capture both feeds in one frame.*

**June Vale** I put that patch on her myself. Once.  `MR_match_01`

**Player hero • AJAX default** What time does she get here?  `MR_match_02`

**June Vale** Six. It’s five forty-nine.  `MR_match_03`

**Felix Park** Dispatch, shore gang’s waiting on your signal.  `MR_match_04`

**June Vale** My signal board’s dark. You want to help, get me a hold on that boat.  `MR_match_05`

- Open the emergency desk. → **desk**

**Completion journal**  A boat due at six has already hit the landing. Both bows carry the same repair.

**Unlock**  Unlock dispatch console

### Camera and sound  /  M001

#### C01  /  Impact  ·  35 s

- **+0s**  28mm • Track behind June’s shoulder as a coffee ring trembles. Empty pilot windows cross frame left.
- **+4s**  35mm • Cut on impact to the locked shore side. Keep both crew and audience behind glazing.
- **+11s**  85mm • Felix’s tug radio in June’s hand. Rack to the intact boat on the opposite shore.

**Mix**  Glass tick, wood compression, radio squelch. Kill score immediately.

**Descriptive caption**  Wreck hits. No pilot visible. A second ferry is across the river.

#### C02  /  Once  ·  25 s

- **+0s**  65mm • Diptych of both plates with a persistent notch marker.
- **+5s**  50mm • June taps the scar on her thumb, eyes still on the feed.
- **+10s**  40mm • Clock and square signal box share frame. Ease to normal camera.

**Mix**  Two uneven metal taps. Ferry motor idles on the opposite shore.

**Descriptive caption**  Both welds match. Booth clock reads 5:49.

## M002  /  Eleven Minutes

**Last Ferry  ·  Felix Park  ·  5–12 min  ·  Requires M001**

Stop the launch. Decide where Felix can help.

Start 660 seconds only on accepting a mode at the desk. Hold first. Then walk the safe path to the single chosen job. Visual chalk or post cues and a narrated assist are equivalent. If a mark is missed, the tug circles and the same prompt returns. Allow a fresh attempt until expiry. Fast-forward any unused story time to 18:00 in C03 after clearing crews. A voluntary stand-down is explicit and carries the timeout cost in either mode.

### desk  /  Booth  ·  Talk

*Choose clock mode. The countdown begins on acceptance.*

**Felix Park** I can haul the clinic float clear or put my tug against the ramp. One engine. Pick one job.  `MR_desk_01`

**June Vale** First we stop that departure. The backup signal is outside. If it fails, I have a runner.  `MR_desk_02`

- Take the dock call • eleven active minutes. → **signal**  ·  clock = timed
- Take the dock call • unhurried mode. → **signal**  ·  clock = assist

### signal  /  Signal  ·  Interact

*Send HOLD to the boarding crew.*

**June Vale** Lift the cover. Hold is the square. Wait for a square back.  `MR_signal_01`

- Send the square and verify the return. → **split**  ·  hold = player
- Use the manual shore board. → **board**
- Hand the entire response to June. Both loads will need recovery. → **late**  ·  hold = june

### board  /  Signal  ·  Interact

*Raise the striped board above the rail.*

**Felix Park** Higher. You’ve got a row of vans between you and the wheelhouse.  `MR_board_01`

- Lock the board upright and verify the return. → **split**  ·  hold = player

### split  /  Dock  ·  Choice

*Commit Felix to one job. The second crew will stand clear.*

**Felix Park** Got the square! They’re tying her off. Now look down. Every time that wreck rolls, the ramp jumps a foot.  `MR_split_01`

**June Vale** Clinic boxes are strapped to the white float. We can get them back cold if we move now.  `MR_split_02`

- Save the ramp. Guide Felix under the landing. → **brace**
- Save the medicine. Bring the float to the service pier. → **tow**
- Clear the dock and let both jobs go to recovery. → **late**

### brace  /  RampEdge  ·  Interact

*Position the tug against the chalk mark.*

**Felix Park** Stand on the dry side. Call it when the black tire lines up with the chalk.  `MR_brace_01`

- Signal when tire and chalk overlap. → **brace2**
- Have Felix call alignment. → **brace2**

### brace2  /  RampEdge  ·  Interact

*Secure the shore brace.*

**Felix Park** That’s it. Set the shore lock and get clear.  `MR_brace2_01`

- Set the lock from the shelter. → **braced**  ·  ramp = braced

### tow  /  Pier  ·  Interact

*Guide the medicine float into the empty berth.*

**Felix Park** You see that lot number on the cooler? Forty-one. Tell me when it’s past the post.  `MR_tow_01`

- Signal when the cooler clears the post. → **tow2**
- Have Felix confirm clearance. → **tow2**

### tow2  /  Pier  ·  Interact

*Catch the barge at the service pier.*

**Felix Park** Hit the catch. Leave the line to me.  `MR_tow2_01`

- Close the berth catch. → **cargo**  ·  ramp = cargo

### late  /  Booth  ·  Resolve

*Account for both crews.*

**June Vale**  *[hold = june]* I got a runner through. They’re staying tied up.  `MR_late_01`

**June Vale**  *[hold = player]* Your hold’s still good. Both crews are clear.  `MR_late_02`

**Felix Park** The ramp’s folded. Float’s in the reeds. I’ve got everybody on the wall.  `MR_late_03`

- Call the recovery crews. → **timeout**  ·  ramp = timeout

### braced  /  Dock  ·  Scene  ·  C03

*Watch the minute turn.*

**Felix Park** Ramp’s holding. Cal’s got the recovery cart out for those boxes.  `MR_braced_01`

**June Vale** Six on the dot. Tell me you saw it go.  `MR_braced_02`

- Check the dent. → **dent**

### cargo  /  Pier  ·  Scene  ·  C03

*Watch the minute turn.*

**Felix Park** The clinic’s signed for all six boxes. Don’t put a foot on that ramp.  `MR_cargo_01`

**June Vale** Six o’clock. Look where the wreck was.  `MR_cargo_02`

- Check the dent from the safe rail. → **dent**

### timeout  /  Booth  ·  Scene  ·  C03

*Watch the minute turn.*

**June Vale** Six. There was a whole boat there a second ago.  `MR_timeout_01`

**Felix Park** I’ll tow the float once the water settles. Mark those boxes for inspection.  `MR_timeout_02`

- Check the dent from the safe rail. → **dent**

### dent  /  Dock  ·  Inspect

*Record what survived the disappearance.*

**Player hero • AJAX default** That groove in the handrail. Fresh metal.  `MR_dent_01`

**June Vale** The boat went away. That stayed.  `MR_dent_02`

**Felix Park** Cal wants you in the ice plant. He found something in the drain with your time on it.  `MR_dent_03`

- Photograph the dent and follow the drain line. → **cold**  ·  dent = yes

**Completion journal**  Both crews are accounted for. The damage at Last Ferry is real.

**Unlock**  New recovery route and dock state

### Camera and sound  /  M002

#### C03  /  Six  ·  26 s

- **+0s**  35mm • Match camera across all outcomes at the safe rail. Match-cut the clock to 6:00 after crews clear.
- **+5s**  50mm • Reflection loses the wreck first. Hull disappears from stern to bow without a flash.
- **+13s**  85mm • Stay on fresh metal where the dent remains. Frame brace, clinic cart or recovery flags at edge.

**Mix**  Cancel the second engine over two seconds. Keep water and an ordinary cough of machinery.

**Descriptive caption**  The empty wreck disappears. The dent stays. The real ferry remains tied up.

## M003  /  Ice Receipt

**Ice plant  ·  Cal Ortiz  ·  6–9 min  ·  Requires M002**

Identify a delivery that never happened.

Use a visible temperature lamp and spreading ink as a staging device. There is no second timer. Two choices, two real costs. Keeping groceries saves the school order. Imaging first preserves an auditable signature. Both leave the essential receipt timestamps. Keep the medical cases separate from food trays and unavailable for distribution if recovered late.

### cold  /  Cold  ·  Scene  ·  C04

*Find Cal by the emergency lamp.*

**Cal Ortiz** “When the heat gets mean, keep it Ortiz clean…” No. Makes me sound like I sell soap.  `MR_cold_01`

**Player hero • AJAX default** You the one with the receipt?  `MR_cold_02`

**Cal Ortiz** Yeah. I got a freezer door hanging open and a slip turning to soup. Can you give me two hands?  `MR_cold_03`

**Cal Ortiz**  *[ramp = braced]* Clinic boxes came back with the cart. They’re on hold for inspection. Grocery load’s still here.  `MR_cold_04`

**Cal Ortiz**  *[ramp = cargo]* Clinic’s fine. All this fuss is over tomorrow’s groceries.  `MR_cold_05`

**Cal Ortiz**  *[ramp = timeout]* Felix got the clinic float back. Those boxes stay sealed for the inspector. Give me a hand with the food.  `MR_cold_06`

- Move the groceries first. The signature will bleed. → **food**  ·  priority = food
- Image the receipt first. Some groceries will spoil. → **scan**  ·  priority = record

### food  /  Freezer  ·  Carry

*Move two trays to the reserve cabinet.*

**Cal Ortiz** Take the one marked SCHOOL. I’ll get the heavy end.  `MR_food_01`

- Transfer both trays on the rolling rack. → **food2**

### food2  /  Lamp  ·  Inspect

*Rescue the remaining print.*

**Cal Ortiz** Saved the whole order. All I can read on the bottom line is the tail of a Y.  `MR_food2_01`

**Player hero • AJAX default** What about the carbon roll?  `MR_food2_02`

**Cal Ortiz** You and my aunt would get along.  `MR_food2_03`

- Take the carbon strip to the lamp. → **pieces**  ·  coldFavor = yes

### scan  /  Lamp  ·  Inspect

*Photograph the wet receipt under the shield.*

**Cal Ortiz** One shot. The ink’s already walking.  `MR_scan_01`

**Player hero • AJAX default** Says it was signed for by dispatch.  `MR_scan_02`

**Cal Ortiz** Dispatch hasn’t taken a delivery all afternoon.  `MR_scan_03`

- Seal the image for an independent audit. → **scan2**  ·  auditCopy = yes

### scan2  /  Freezer  ·  Carry

*Separate the spoiled tray.*

**Cal Ortiz** Lost the berries. Mark down a tray against my share. Kitchen’s got to eat the rest of the week.  `MR_scan2_01`

- Move the remaining groceries to reserve. → **pieces**

### pieces  /  Lamp  ·  Compare

*Rebuild the label strip in feed order.*

**Cal Ortiz** The roll tears right through the little printed boat. Get the two halves together. Then read down.  `MR_pieces_01`

- Bow above stern, then the clock strip. → **invoice**
- Clock strip first, then both halves. → **flip**
- Let Cal fit the matching edges. → **invoice**

### flip  /  Lamp  ·  Talk

*Correct the inverted label.*

**Cal Ortiz** That gives us a boat going straight down. I get enough of that outside.  `MR_flip_01`

- Put the matching boat above the time. → **invoice**

### invoice  /  Lamp  ·  Scene  ·  C05

*Compare issue time and delivery time.*

**Cal Ortiz** Printed five forty-nine. Delivered six. It even charged us for unloading.  `MR_invoice_01`

**Player hero • AJAX default** Did the scale move?  `MR_invoice_02`

**Cal Ortiz** Zero pounds. The local printer caught it when the dispatch feed skipped. Yesterday’s roll did it too.  `MR_invoice_03`

**Cal Ortiz** Somebody circled that one and wrote “two coffees” in the margin. Bea’s across the street. Tell her the berries—  `MR_invoice_04`

**Cal Ortiz**  *[priority = food]* Actually, tell her she’s getting every last one.  `MR_invoice_05`

**Cal Ortiz**  *[priority = record]* Tell her I owe her a tray.  `MR_invoice_06`

- File both timestamps and yesterday’s annotation. → **counter**  ·  invoice = yes

**Completion journal**  The scanner printed a signed receipt for a crossing the crew prevented.

**Unlock**  Invoice evidence and cold-store favor or audit copy

### Camera and sound  /  M003

#### C04  /  The jingle  ·  28 s

- **+0s**  35mm • Through strips of cold-room vinyl, follow Cal backward to his lamp.
- **+4s**  65mm • Find the slipping paper beside the dripping drain, then the open cabinet.
- **+10s**  32mm • End on two action targets, never force a walking direction.

**Mix**  Compressor in B flat, pencil taps in time to Cal, no backing song.

**Descriptive caption**  Water reaches the ink. The freezer is open.

#### C05  /  No weight  ·  25 s

- **+0s**  90mm • Hold on 17:49 and 18:00 in large type.
- **+5s**  50mm • Pan across a dead scale to a previous roll pinned behind it.
- **+11s**  75mm • Pencil circles two coffees. Cal turns the sheet away from the lamp.

**Mix**  Printer chattering, a stopped fan, then a distant diner chime.

**Descriptive caption**  Scale reads zero. A second receipt says two coffees.

## M004  /  Two Coffees

**Diner  ·  Bea Franklin  ·  6–8 min  ·  Requires M003**

Learn who saw the earlier crossing.

Play after the diner rush. Felix is here to cover the counter and was present yesterday morning. Let him reach the diner offscreen during M003 or delay his entrance until C06. The board shows a job classification only. June confirms the name privately after asking permission. Give the player time to study the two stubs.

### counter  /  Diner  ·  Talk

*Ask Bea about yesterday’s breakfast shift.*

**Bea Franklin** If it’s about the eggs, you ordered them that way.  `MR_counter_01`

**Player hero • AJAX default** Cal sent me. Two coffees.  `MR_counter_02`

**Bea Franklin** You’ll have to narrow that down considerably.  `MR_counter_03`

**Bea Franklin**  *[priority = food]* Is that my fruit list? Good. We can still do the special.  `MR_counter_04`

**Bea Franklin**  *[priority = record]* And there goes the special. Put the chalk down, I’ll spell “substitution” myself.  `MR_counter_05`

**Bea Franklin** Breakfast crew’s off the grill now. Felix just came in. He did the counter yesterday. He owes me a shift every time he breaks a window.  `MR_counter_06`

- Was anybody here twice yesterday? → **regular**
- I need to check a time, not a name. → **quiet**

### regular  /  Diner  ·  Talk

*Let Bea set the ground rules.*

**Bea Franklin** You ask a question like that in here and half the room calls a lawyer. Leave names out of it.  `MR_regular_01`

**Player hero • AJAX default** Fair. Just the time, then.  `MR_regular_02`

- Ask for the order stubs. → **cups**

### quiet  /  Diner  ·  Talk

*Let Bea set the ground rules.*

**Bea Franklin** A person who understands breakfast. You can stay.  `MR_quiet_01`

**Player hero • AJAX default** Can I see the stubs without the account numbers?  `MR_quiet_02`

**Bea Franklin** Already tore those off.  `MR_quiet_03`

- Compare both stubs. → **cups**

### cups  /  Till  ·  Scene  ·  C06

*Match the duplicate order to a shift.*

**Bea Franklin** First cup at seven twelve. Replacement at seven twenty-three. Both black. Both with a lid punched for a left thumb.  `MR_cups_01`

**Felix Park** I cut those lids. One of our relief pilots can’t get his glove around the little tab.  `MR_cups_02`

**Player hero • AJAX default** Why’d he need the second one?  `MR_cups_03`

**Felix Park** Dropped the first one when he saw himself walk in.  `MR_cups_04`

- Did the two of them speak? → **speak**
- How did you know which one stayed? → **keys**

### speak  /  Till  ·  Talk

*Hear Felix’s account.*

**Felix Park** One in the doorway said “Don’t let her sail.” The one at the counter said exactly what I would’ve said.  `MR_speak_01`

**Player hero • AJAX default** Which was?  `MR_speak_02`

**Felix Park** Well, Bea’s working.  `MR_speak_03`

**Bea Franklin** Thank you.  `MR_speak_04`

- Check the hook behind the till. → **hook**

### keys  /  Till  ·  Talk

*Hear Felix’s account.*

**Felix Park** I didn’t. I went around back to breathe. When I came in there was one man and a lot of coffee on the floor.  `MR_keys_01`

**Bea Franklin** He mopped it up. That’s how I know which one stayed.  `MR_keys_02`

- Check the hook behind the till. → **hook**

### hook  /  Till  ·  Compare

*Identify the roster entry that fits both cups.*

**Bea Franklin** Mark on the bottom’s a little wheel with a line through it. Look at the relief board.  `MR_hook_01`

- Relief pilot, off rotation. → **pilot**
- Tug operator, on rotation. → **tug**

### tug  /  Till  ·  Talk

*Compare the sleeve with Felix’s mark.*

**Felix Park** Tug’s a hook. I’m right there under the soup of the day.  `MR_tug_01`

- Choose the crossed wheel for relief duty. → **pilot**

### pilot  /  Diner  ·  Talk

*Arrange a private meeting.*

**Bea Franklin** That’s as far as that piece of paper takes you. June can ask if he wants to talk.  `MR_pilot_01`

**Player hero • AJAX default** Who wrote on the receipt?  `MR_pilot_02`

**Bea Franklin** I did. Folks forget a face. They remember buying the same man breakfast twice.  `MR_pilot_03`

**June Vale** I heard back. He’ll meet you. Come by the booth and take him something for me.  `MR_pilot_04`

- Leave the stubs with Bea. → **tool**  ·  witness = yes

**Completion journal**  Yesterday a relief pilot came back twice. June has something of his.

**Unlock**  A private introduction to the pilot

### Camera and sound  /  M004

#### C06  /  Left handed  ·  28 s

- **+0s**  50mm • Bea sets cups where two people would sit. Felix turns them both toward one stool.
- **+4s**  85mm • Match lids to the same thumb position. Let Felix stop wiping the counter.
- **+9s**  35mm • Show an empty doorway in the mirror behind him. Do not materialize the pilot here.

**Mix**  Ceramic clink, till, short empty space after Felix’s last word.

**Descriptive caption**  Two cups. Both lids cut for the same glove.

## M005  /  The Borrowed Ratchet

**Dispatch  ·  June Vale  ·  7–10 min  ·  Requires M004**

Return a tool and hear the pilot’s account.

Resolve the winch anchor before spawning Longstrike. Stage a private exchange at the open ramp or the depot, with no bystanders in hearing range. The pilot is lending testimony voluntarily. His refusal is final. The ratchet was returned last Sunday, loaned again today and stays with him until his next visit.

### tool  /  Booth  ·  Talk

*Collect June’s ratchet for Longstrike.*

**June Vale** He gave me permission to tell you. Longstrike. I trained him before he ever wore that patch.  `MR_tool_01`

**Player hero • AJAX default** He still works for you?  `MR_tool_02`

**June Vale** He still fixes things on Sundays. As far as payroll’s concerned we’re strangers.  `MR_tool_03`

**June Vale** Take him my ratchet. He brought it back Sunday and left the winch half done. I’d like a working winch.  `MR_tool_04`

**June Vale**  *[ramp = braced]* He’s on the ramp. Walk around the barricade on the town side.  `MR_tool_05`

**June Vale**  *[ramp = cargo]* Ramp’s out. He’s at the depot working on the spare winch.  `MR_tool_06`

**June Vale**  *[ramp = timeout]* Both crews are using the depot. You’ll find him by the spare winch.  `MR_tool_07`

- Sign out the ratchet. → **where**  ·  ratchet = held

### where  /  Booth  ·  Route

*Follow the safe meeting marker.*

- [ramp = braced] Walk to the open ramp. → **onRamp**
- [ramp = cargo] Walk to the bus depot. → **atBus**
- [ramp = timeout] Join the recovery crews at the depot. → **atBus**

### onRamp  /  Ramp  ·  Talk

*Approach the pilot at the shore winch.*

**Longstrike** Watch the third board. Still floats at one end.  `MR_onRamp_01`

**Player hero • AJAX default** Felix said the ramp would hold.  `MR_onRamp_02`

**Longstrike** Felix says that about his marriage. Step over it.  `MR_onRamp_03`

- Hand over June’s borrowed tool. → **click**  ·  ratchet = returned

### atBus  /  Depot  ·  Talk

*Find the pilot beneath the route sign.*

**Longstrike** If you’re here about the last bus, you missed it.  `MR_atBus_01`

**Player hero • AJAX default** If you’re here about the last boat, so did you.  `MR_atBus_02`

**Longstrike** You sound like June.  `MR_atBus_03`

- Hand over June’s borrowed tool. → **click**  ·  ratchet = returned

### click  /  Meeting  ·  Scene  ·  C07

*Wait for him to finish the repair.*

**Longstrike** You hear that little double click? June fixed the spring with a piece of her hair clip. I’ve bought her three new ones.  `MR_click_01`

**Player hero • AJAX default** Ratchets?  `MR_click_02`

**Longstrike** Hair clips.  `MR_click_03`

**Longstrike** All right. What did Bea tell you?  `MR_click_04`

- You saw another man come in. → **warn**
- I’d rather hear it from you. → **listen**

### warn  /  Meeting  ·  Talk

*Let him correct the account.*

**Longstrike** A man in my coat came in. I knew the tear in the cuff. I’d done it that morning on a cleat.  `MR_warn_01`

**Player hero • AJAX default** And his face?  `MR_warn_02`

**Longstrike** I shave it every day.  `MR_warn_03`

- Ask about the boat. → **truth**

### listen  /  Meeting  ·  Talk

*Let him lead.*

**Longstrike** I thought I’d fallen asleep in my chair. Then Bea put a towel in my hand. Wet coffee, real towel.  `MR_listen_01`

**Player hero • AJAX default** Take your time.  `MR_listen_02`

**Longstrike** That’s the part I can’t seem to hang on to.  `MR_listen_03`

- Ask about the boat. → **truth**

### truth  /  Meeting  ·  Talk

*Establish what happened yesterday.*

**Longstrike** I went straight down to the landing. There she was against the wall, glass out, rail bent. I held the morning run.  `MR_truth_01`

**Longstrike** By the time I got back for the second cup, the whole thing had gone clear. What came across after was a perfectly good boat.  `MR_truth_02`

**Player hero • AJAX default** You saw a wreck yesterday and kept it quiet?  `MR_truth_03`

**Longstrike** I called it in. Command moved the sailing times. This morning they asked me which of my crew had been talking to the radio station.  `MR_truth_04`

- Who else saw it? → **crew**
- Why trust me now? → **today**

### crew  /  Meeting  ·  Talk

*Respect the crew’s boundary.*

**Longstrike** I’m going to leave them out of this. I’d like you to do the same for me.  `MR_crew_01`

**Player hero • AJAX default** No crew list. No names.  `MR_crew_02`

- Agree on safe wording. → **terms**

### today  /  Meeting  ·  Talk

*Listen before asking for permission.*

**Longstrike** I saw that boat stay tied up. Somebody on this bank finally listened.  `MR_today_01`

**Player hero • AJAX default** What can I tell people?  `MR_today_02`

- Agree on safe wording. → **terms**

### terms  /  Meeting  ·  Choice

*Confirm what may leave this conversation.*

**Longstrike** You can tell them to hold a crossing when the signals disagree. You can say there’s been more than one bad reading.  `MR_terms_01`

**Longstrike** Leave out my voice, the shift, the place we met. Keep my name out.  `MR_terms_02`

- Only the safety instructions and repeated readings. → **consent**
- Can I play Dev a clip in private? → **noTape**

### noTape  /  Meeting  ·  Talk

*Accept the refusal.*

**Longstrike** No. He knows my voice. He’s been calling my ball games since I was twelve.  `MR_noTape_01`

**Player hero • AJAX default** Understood. No recording.  `MR_noTape_02`

- Keep only the approved safety summary. → **consent**

### consent  /  Meeting  ·  Talk

*Leave the tool with the pilot.*

**Longstrike** One more thing. See that green case by the steps? Every new departure order this week came in on paper.  `MR_consent_01`

**Player hero • AJAX default** Who signs them?  `MR_consent_02`

**Longstrike** Ask the clerk who keeps the originals.  `MR_consent_03`

**Longstrike** And tell June I’ll come by Sunday.  `MR_consent_04`

- Take the approved summary to KMRV. → **studio**  ·  consent = yes

**Completion journal**  Longstrike saw the wreck yesterday. He authorized a safety warning without attribution.

**Unlock**  Witness consent and redacted summary

### Camera and sound  /  M005

#### C07  /  The extra tooth  ·  26 s

- **+0s**  75mm • Close on the hero passing the ratchet handle first.
- **+4s**  85mm • Hold on the glove tear and a double click against the winch.
- **+11s**  50mm • Two-shot from the side. Anchor all tracks to the winch for both locations.

**Mix**  Two dry clicks, no score until the smile. Use bus air brake or lapping water by route.

**Descriptive caption**  A repaired ratchet clicks twice. Longstrike relaxes.

## M006  /  Keep My Name Out

**KMRV 94.7  ·  Dev Mercer  ·  5–8 min  ·  Requires M005**

Warn the valley without exposing the witness.

Dev’s forty seconds is a joke about station scheduling. Loop instrumental music while the player considers the choice. The broadcast and private advisory are newly voiced. The overnight loop reads the matching KMRV callback. Deliver C11 on the dry side of the railing, then C12 at the desk. If the booth is streamed out, use its secure drawer at the fallback console.

### studio  /  Studio  ·  Scene  ·  C08

*Meet Dev during the station break.*

**Dev Mercer** Got forty seconds before I have to pretend to like a song about a pickup truck.  `MR_studio_01`

**Player hero • AJAX default** I’ve got a warning about the ferry. Two bad readings. No attribution.  `MR_studio_02`

**Dev Mercer** I’ve got a listener recording. You can hear somebody calling down the pier. Let me play—  `MR_studio_03`

**Player hero • AJAX default** No. Somebody on that tape could lose their job.  `MR_studio_04`

**Dev Mercer** Right. We do a clean read. What can we prove?  `MR_studio_05`

- Show the matched welds and the print times. → **proof**
- Would you run this without an interview? → **ethics**

### ethics  /  Studio  ·  Talk

*Set the standard for the report.*

**Dev Mercer** I’d love an interview. I’d also love to keep getting invited to my sister’s house. Let’s do the useful bit first.  `MR_ethics_01`

- Verify the evidence without the recording. → **proof**

### proof  /  Studio  ·  Compare

*Prepare a safe bulletin.*

**Dev Mercer**  *[priority = food]* Carbon strip’s legible. I can confirm the time. I won’t call that a signature.  `MR_proof_01`

**Dev Mercer**  *[priority = record]* That’s a good scan. We keep the image off the public feed. Too much handwriting on it.  `MR_proof_02`

**Dev Mercer** Two clocks disagree. The crew has a procedure. Leave the rest for the investigation.  `MR_proof_03`

- Use only the approved safety text. → **decision**
- Include the exact time of the earlier sighting. → **redact**

### redact  /  Studio  ·  Talk

*Remove the detail that identifies the shift.*

**Dev Mercer** That puts it down to two people on duty. Take the time out too.  `MR_redact_01`

- Clear the time and use the safety text. → **decision**

### decision  /  Studio  ·  Choice

*Choose who hears the warning. Both routes protect the witness.*

**Dev Mercer** If we go on air, everybody gets it at once. Might put a line of cars on the high road.  `MR_decision_01`

**Dev Mercer** Or June walks it through the crews. Quieter, slower. Anybody out on their own has to wait for a sign.  `MR_decision_02`

- Broadcast a fresh, anonymous safety bulletin. → **air**  ·  warningMode = public
- Brief the crews privately and post instructions. → **wire**  ·  warningMode = private

### air  /  Studio  ·  Scene  ·  C09

*Listen to the live bulletin.*

**Dev Mercer** KMRV, ninety-four seven. A crossing advisory for Mercy’s Reach. Crews have reported conflicting signals more than once.  `MR_air_01`

**Dev Mercer** If signals disagree, stay ashore. Wait for both crews to confirm before you board. Keep the service lane clear for medical traffic.  `MR_air_02`

**Dev Mercer** We’ll repeat that after the weather.  `MR_air_03`

**June Vale** I’ve got cars backing up at the turn. I’ve also got a dozen people helping us direct them.  `MR_air_04`

- Log the public bulletin. → **close**  ·  publicNotice = yes

### wire  /  Studio  ·  Scene  ·  C10

*Confirm both crews received the message.*

**June Vale** Shore crews, repeated signal faults. If signals disagree, hold boarding until both ends confirm. Post it at the approaches. Read it back.  `MR_wire_01`

**Felix Park** Hold on a mismatch. Both ends confirm. I’ll take the road sign.  `MR_wire_02`

**June Vale** Other bank confirms by board. Give me a few minutes to get the sign up at the turn.  `MR_wire_03`

**Dev Mercer** Weather and a song, then. For once I’ve got a scoop and I’m going to bed early.  `MR_wire_04`

- Log the acknowledgments. → **close**  ·  crewTrust = yes

### close  /  Dock  ·  Scene  ·  C11

*Return to June at the safe rail.*

**June Vale**  *[ramp = braced]* Tomorrow’s first crew can use the ramp. The clinic’s keeping a replacement order open.  `MR_close_01`

**June Vale**  *[ramp = cargo]* Clinic called to say thanks. We’re boarding buses until the ramp’s fixed.  `MR_close_02`

**June Vale**  *[ramp = timeout]* Repair crew starts at dawn. Clinic’s getting a replacement delivery by road.  `MR_close_03`

**June Vale**  *[warningMode = public]* Dev got it right. I’m going to have to tell him. That’ll cost me.  `MR_close_04`

**June Vale**  *[warningMode = private]* Both signs are up. Folks are passing it down the line.  `MR_close_05`

**Player hero • AJAX default** Longstrike said he’d be by on Sunday.  `MR_close_06`

**June Vale** Good. I made too much stew.  `MR_close_07`

**Player hero • AJAX default** Did you ever finish that speech?  `MR_close_08`

**June Vale** I got as far as the word “leaving.”  `MR_close_09`

- Help June shut the booth. → **end**

### end  /  Booth  ·  Scene  ·  C12

*Read the note tucked into the dispatch drawer.*

**June Vale** Look at that. Somebody’s been asking for the original crossing agreement. Three times this week.  `MR_end_01`

**Player hero • AJAX default** Did they get it?  `MR_end_02`

**June Vale** We’ve had the same page missing since I started here. Ask Arthur Bell why the page before it’s gone now, too.  `MR_end_03`

- Add Arthur Bell to contacts. Finish The Last Crossing. → **END**  ·  arcComplete = yes

**Completion journal**  The crews know what to do. A question about the old crossing agreement remains.

**Unlock**  A02 and A08, A09, A10, A12, A14 available

### Camera and sound  /  M006

#### C08  /  Forty seconds  ·  30 s

- **+0s**  35mm • Move through a wall of local gig flyers toward Dev’s raised finger.
- **+4s**  65mm • His hand hovers above play. Release the button unpressed.
- **+10s**  40mm • Dev turns from console to player and lifts both headphone cups.

**Mix**  Music bed fades to instrumental loop. Never play identifiable source audio.

**Descriptive caption**  Playback is canceled. Dev prepares a new bulletin.

#### C09  /  On air  ·  32 s

- **+0s**  50mm • Tally lamp illuminates beside ON AIR lettering.
- **+5s**  35mm • Cut to diner radio. Bea turns it toward the line, captions remain uninterrupted.
- **+14s**  65mm • Return through glass as drivers make space for the marked lane.

**Mix**  Dry broadcast master over diegetic radio tail. No extra voice beneath bulletin.

**Descriptive caption**  A public warning airs. Traffic shifts aside.

#### C10  /  The small net  ·  30 s

- **+0s**  50mm • ON AIR goes dark on the talkback strip. Keep the music deck running.
- **+5s**  65mm • Follow two return lamps with separate shore labels.
- **+13s**  35mm • A folding sign opens on the near bank. Cut back before Dev speaks.

**Mix**  Two return pips and wood hinges, instrumental bed stays on air.

**Descriptive caption**  Both crews acknowledge. The public channel keeps playing music.

#### C11  /  The word leaving  ·  38 s

- **+0s**  35mm • Return to the dent from C03 at dusk. Show the actual ramp state.
- **+6s**  50mm • Walk beside June for three paces. Her hand pauses above the crease.
- **+14s**  65mm • Stay in profile after the last line. Give her two quiet seconds.

**Mix**  One unpaired metal tap, boots stop, almost no river under leaving.

**Descriptive caption**  June folds her retirement speech and puts it away.

#### C12  /  The page before  ·  27 s

- **+0s**  65mm • Insert of drawer, three request stamps, old staples.
- **+4s**  85mm • Show torn fibers beside a clean older gap. Keep page numbers legible.
- **+10s**  35mm • Back through the door as June locks the drawer. Return movement to player.

**Mix**  Single key turn resolves the two-click motif. Bring the street back up.

**Descriptive caption**  Two pages are missing. One tear is fresh.

## The sound of Thornwind Canyon

**Music**   Original three-note motif D–A–E. Let the first two notes sound like the relay on the radio. The last one arrives only when June turns the key. Use a restrained electric baritone guitar, prepared piano and brushed drum. Leave room for river slap and bad jokes. No cultural shorthand.

**M001–002**   Pull score on impact. Once the hold is confirmed bring in a 72 BPM pulse under the tug. At one minute add a second, quieter pulse on the offbeat. No volume spike at zero. Replace the missing motor with ordinary shore sound.

**M003–004**   Move the pulse to the cold plant. Let the compressor fall away on the phantom charge. Diner has no underscore. Cup rhythm uses the same spacing as the rivet taps.

**M005–006**   Record two takes of the ratchet from both locations. Keep the exchange dry. Let the final chord come from the drawer key and the first bar of the street cue. Radio ducks under dialogue. Caption each signal, include directional icons, offer reduced-motion locked framing, user-controlled subtitle advance and skip with recap.

**Recording**   All times are editorial targets. Start dialogue on shot one unless a shot is purely an insert. Extend holds to accommodate performance or localization. No lip movement during thoughts or silent choices. Bank neutral, urgent and tired breaths separately. Never let an ambient line talk over a clue. Record the emergency and live radio versions clean, then process in the mix.

| Actor | Voice | Scripted | Supplemental |
|---|---|---|---|
| PLAYER | Player hero • AJAX default | 31 | 0 |
| N001 | June Vale | 44 | 10 |
| N008 | Felix Park | 24 | 8 |
| N002 | Cal Ortiz | 18 | 3 |
| N005 | Bea Franklin | 14 | 4 |
| W09 | Longstrike | 22 | 3 |
| N003 | Dev Mercer | 14 | 4 |

## Incidental dialogue and radio

Use named triggers once per relevant visit, with a 90-second per-speaker cooldown on repeatable idle lines. Response pairs play in order. Timer cues supersede idle chatter and fire once at threshold crossing only in timed mode. Suppress stale cues after load. E01 and E02 remain separate zone events. Queue their starts while A01 owns their actors.

| Key | Place / trigger | Gate | Voice | Line |
|---|---|---|---|---|
| MR_A01_B01 | Booth / idle_before_offer | — | J | Twenty-three years. Twenty-three winters. Maybe I’ll lead with the winters. |
| MR_A01_B02 | Booth / on_defer | — | F | June, your coffee’s going to need a life jacket. |
| MR_A01_B03 | Dock / near_idle | — | F | Deck’s empty. I can see all the way down the aisle. |
| MR_A01_B04 | Signal / timer_480 | — | J | Eight minutes. Watch the square on the far bank. |
| MR_A01_B05 | Signal / timer_240 | hold = player | F | Four minutes. I’ve still got the engine. |
| MR_A01_B06 | Signal / timer_240 | hold = unset | J | Four minutes. I’ve got a runner ready. |
| MR_A01_B07 | Signal / timer_060 | — | J | One minute. Everybody behind the rail. |
| MR_A01_B08 | Signal / timer_015 | — | F | Fifteen seconds. Clear the line. |
| MR_A01_B09 | Signal / timer_000 | — | J | Clear the landing. I’m taking the desk. |
| MR_A01_B10 | Signal / retry_hold | — | J | No square back yet. Try the board beside you. |
| MR_A01_B11 | RampEdge / miss_mark | — | F | Bring it back a little. Watch the white stripe. |
| MR_A01_B12 | Pier / miss_mark | — | F | Missed the post. I’ll bring her round again. |
| MR_A01_B13 | Cold / idle_after | priority = food | C | Ice plant pancakes. That’s a name with a future, right? |
| MR_A01_B14 | Cold / idle_after | priority = record | C | Next pay envelope, first thing, Bea gets her berries. |
| MR_A01_B15 | Diner / idle_before_interview | — | B | If the sign says breakfast all day, that includes today, Felix. |
| MR_A01_B16 | Diner / idle_before_interview | — | F | That sign’s cost me two good afternoons. |
| MR_A01_B17 | Diner / idle_after | — | B | I washed your two cups. If you need to look again I’ve still got the lids. |
| MR_A01_B18 | Depot / idle_pilot | — | L | You’d think there’d be one wrench in this place the size it says on the handle. |
| MR_A01_B19 | Ramp / idle_pilot | — | L | I’ve got the pin in. Anybody want to try the handle? |
| MR_A01_B20 | Meeting / reenter_until_consent | — | L | I can wait. That boat’s going nowhere. |
| MR_A01_B21 | Studio / idle_before_decision | — | D | Could somebody please write a song about a sensible little hatchback? |
| MR_A01_B22 | Booth / return_after | ramp = braced | J | Watch the wet boards. We just got the ramp back. |
| MR_A01_B23 | Booth / return_after | ramp = cargo | J | Bus stop’s past the diner. You can follow the coffee cups. |
| MR_A01_B24 | Booth / return_after | ramp = timeout | J | Got a bus every half hour until the boards come in. |
| MR_A01_B25 | Diner / return_after | warningMode = public | B | Heard that bulletin three times. Even the cook’s checking for a second signal. |
| MR_A01_B26 | Diner / return_after | warningMode = private | B | I made copies of the sign for the tables. Somebody’s got to tell the people eating pie. |
| MR_A01_B27 | Studio / kmrv_before | — | D | You’re on ninety-four seven. Big game’s been moved again. Call the gym before you pack the bus. |
| MR_A01_B28 | Studio / kmrv_after | warningMode = public | D | A reminder from both shores. Conflicting signals mean wait for confirmation at both ends. Leave the service lane clear. |
| MR_A01_B29 | Studio / kmrv_after | warningMode = private | D | Route change at the school. Keep the turn clear. And somebody come get the trombone you left at the station. |
| MR_A01_B30 | Booth / after_A01 | — | J | Arthur’s number is in the book. Call before you visit. He likes to know how much coffee to make. |
| MR_A01_B31 | Cold / E02_wait | — | C | I’ll bring the spare cable when the counter clears. |
| MR_A01_B32 | Dock / E01_wait | — | F | I’ve got the tug. Just give me a minute to clear this landing. |

## Props, documents and environmental storytelling

| Asset / scene | Copy | Direction |
|---|---|---|
| EV01 Twin plate study / near | Starboard plate • three rivets • hook below third. Opposite bank live confirmation received. | Keep the two stills side by side. A player can pin just the text. |
| EV02 Pier damage report / dent | Landing rail struck before six. Vessel absent at six. Damage remains. Far departure held. | Visible in every later state. |
| EV03 Cold-store reconciliation / invoice | Local spool 17:49 / claimed delivery 18:00 / measured load 0 lb / unloading fee $18.00. Duplicate feed. No physical delivery verified. | Never share a raw signature with the station. |
| EV04 Yesterday’s carbon / invoice | Dock order / missing scale event / pencil note “two coffees” / lower edge missing. | Open the diner lead after reading. |
| EV05 Breakfast stub pair / cups | 07:12 black, left vent. 07:23 remake, left vent. Wheel crossed through. Customer numbers removed. | Display with text labels. Leave originals in the diner. |
| EV06 Approved copy / consent | Repeated conflicting signals. Hold boarding until both crews confirm. Keep the medical lane clear. | Only this sanitized record enters the radio workflow. |
| EV07 Drawer slip / end | Reading room request 03 • Thornwind Agreement • transportation annex. Last audit missing p. 18. Today missing pp. 17–18. Refer to Arthur Bell. | Lead into A02. This is a finding aid, not the original agreement. |
| EV08 Reach Dispatch • yesterday / counter | CROSSING RUNS LATE AGAIN / The morning ferry resumed after an unscheduled hold. The company blamed a loose connector. Merchants have asked for receipts for the delay. The diner will accept an apology in small bills. | Optional clipping in the menu. |
| EV09 Reach Dispatch • evening board / close | SERVICE UPDATE / Follow instructions at both approaches. The clinic lane stays open. The school gym has room for anyone waiting for a ride. Please return borrowed chairs. | Post in both routes. No identifying detail. |

## Location bindings

| Anchor | Set | Required | Fallback |
|---|---|---|---|
| Booth | R01 dispatch booth | Stop bar, desk, viewer, drawer | Outside duplicate console if interior unloaded |
| Dock | Last Ferry landing near proposed XY 10000, −36000 cm | Dent, bent rail, empty boat and far-bank feed | Observation line behind barriers |
| Signal | Signal shelter | Square button, striped board and live confirmation | Duplicate input beside booth |
| RampEdge | Dry ramp shelter | Chalk sight and shore lock | Booth remote |
| Pier | Service pier | Berth post and catch | Shore camera with input |
| Cold | R03 ice plant | Drain, emergency light, cart | Refrigeration van |
| Freezer | Ice plant reserve bay | Two trays on a shared rack | Transfer from standing height |
| Lamp | Ice plant workbench | Printer roll, lamp, label fragments | Portable lit clipboard |
| Diner | R02 diner | Front counter and wall phone | Serving window |
| Till | Diner side station | Sunday relief board and two stubs | Photograph at window |
| Ramp | Reopened shore winch | Dry section only, beyond scene barrier | Meeting at adjacent safe ramp approach |
| Depot | Bus shelter | Spare winch and service sign | Curbside winch clear of traffic |
| Meeting | Resolve using ramp state | braced uses Ramp, cargo or timeout uses Depot | Use same shot marks relative to prop |
| Studio | R05 KMRV booth | Mic, edit pads and two return lights | Station van outside diner |

## Consequences and continuity

| Dock | Pilot | Ramp | Clinic | Visible state | Later |
|---|---|---|---|---|---|
| braced | Ramp | usable | inspection | Felix braces landing. Cal recovers sealed boxes. Clinic orders replacement stock. | T3 normal ramp |
| cargo | Depot | closed | delivered | Service pier open for supplies. Passengers use bus shelter. | T3 add tow unless repaired |
| timeout | Depot | closed | recovered for inspection | Recovery flags and spare winch. Road replacement dispatched. | T3 add tow unless repaired |

Every branch keeps the bent handrail and removes the projected wreck. Preserve the original ramp outcome even after repairs. Store later usability separately. Restore the actual ferry only after a safe release from dispatch. Personal favors are optional and never block the investigation.

**Food**  Cal lends a compressor during a later outage. The receipt remains a lead. **Record**  A private audit scan supports Second Shift. Bea replaces the berry dish. The side arc stays playable without either favor.

**Public**  Traffic diversion, KMRV repeats and access to the public-warning condition in A06. Other vote conditions still apply. **Private**  Crew trust and approach signs. No on-air warning. A01 never directly sets the vote. Do not automatically give A04 evidence or A21 pilot service.

**Closing scene**  Completing the drawer interaction unlocks A02, A08, A09, A10, A12 and A14 under the current Zone Bible. A02 opens on Arthur’s missing-page investigation. Completing A01 does not end the zone crisis.

## Integration appendix

### Claude handoff • A01

Place this directory at `Docs/Zones/MercysReach/LastCrossing/` in the active repository. Keep the original three zone files one level above. Treat this expansion as the authored A01 script and the parent JSON as the zone registry. Preserve the existing mission IDs and save compatibility. No production code, audio, models or Level Sequence assets are supplied.

### First implementation pass

Read the parent Zone Bible, check local changes and review existing RPG code. Run the included tests. Map the definitions below onto existing types through a versioned adapter. Keep unrelated sessions and project files intact. Start with the watch offer, live match, hold and three dock outcomes. Exercise the whole chain with placeholder bindings in a test instance before final camera work. Do not replace a working conversation system or create parallel save managers. Report naming collisions before changing existing IDs.

### Files and semantics

- Data/contract.json defines the namespace, entry, exits, timer nodes, expiry and persistent fields. Data/missions.json defines six ordered objectives, journal entries and rewards. Data/nodes.json contains the authoritative scene graph. Runtime key prefix MR_A01_ for local nodes and flags. Do not add the prefix twice to line or option IDs.
- Each node resolves an anchor, updates the objective and presents lines in array order. Filter line.when and edge.when by exact equality of all fields. Missing value equals the literal unset. Empty conditions always match. Gates never evaluate prose. The first visit to a dialogue may start a sequence. Scene skip applies its recap and leaves the player at the same available interaction with no automatic choice.
- Each edge has a stable ID, intent label, action, destination and assignments. Apply assignments once when the action succeeds. Route by destination. A transition leaving a mission commits its journal, completion ID and first-clear reward atomically. At END mark A01 complete and expose followOn. Preserve node and edge IDs rather than array indices. Action next can be continued from captions after required interaction. When only one movement route matches, activate that waypoint. Fire its transition upon arrival.
- Data/lines.json contains subtitle text, speaker key, conditions and source. Resolve speaker with Data/cast.json. Recording.csv is a derived voice sheet. No actual player name or classified information belongs in the approved advisory. For public or private distribution generate only the explicitly scripted air or wire lines. Do not send quest log strings to a radio text-to-speech service.
- Data/sequences.json contains 12 camera plans including variant C03 bindings. Shot times are seconds and lens suggestions are mm. Align the first cut with scene entry. Hold the last shot for longer performances. Bind cameras relative to the indicated prop. Data/anchors.json gives alternate set locations. Data/outcomes.json translates ramp into visible results.
- Data/evidence.json includes prop copy and placement. Spawn EV01 in stages, enabling its completed journal entry only after both welds are recorded. EV02–07 track required story interactions, with EV05 a private memory only. EV08–09 are optional reading. Data/ambient.json links supplemental triggers to line IDs. Resolve E01_wait and E02_wait as queue acknowledgments only. A01 does not complete public events.

### State ownership and timer

Start at offer with no flags. Use one authoritative clock. Clock selection occurs at desk. clock=timed grants 660 active seconds. clock=assist grants unlimited time and the same outcomes via stand-down. Only timerNodes consume time, during controllable play. Suspend in menus, dialogue, accessibility prompts, system loading, cutscenes and travel. Store integer remaining milliseconds in the engine and convert the text harness seconds at the boundary. Freeze world scheduling for participants during the incident. Reconcile the story clock at 18:00 in C03. No countdown during M001.

At zero in any active timer node, cancel the action, preserve hold=player if previously verified, otherwise set hold=june, then enter late. For a simultaneous completion and expiry use authoritative stamps. Only a completion strictly before expiry wins. Cancel callbacks on leaving active nodes. Accept one shore lock maximum. Missed alignment repeats on the same step. Do not reset the timer on retry. When a player walks out, persist the running state and suspend it for travel. No offline failure. A replay uses a separate transient record.

Keep clock, hold, ramp, priority, warningMode and dependent evidence scoped to A01. Mirror warningMode at M006.warningMode for the parent campaign. Keep A04.warning separate. Save completed IDs, grants, active node, line cursor, choices, remaining time, crew assignments, cue history and world object states before travel and immediately after irreversible choices. Use the current checkpoint on death. Re-enter through an accessible safe marker. Restore the selected variant without rerunning the impact. During a simultaneous zone event let scheduled contacts temporarily use a relief worker. In co-op use the host story, one party decision and a safe catch-up point for late joins.

### Text rehearsal

With Python 3.10+ from this directory run `python play.py --test` or `python play.py`. Windows can use `py -3 play.py --test`. Pick a number. Use 0 at an active timed step to force expiry. In this rehearsal no wall time elapses. It exercises scripted choices, not Unreal timing, camera behavior, pathfinding, audio or save I/O. Tests.txt records the generated graph audit. The scripts require no account, network or third-party dependencies.

### Engine acceptance

1. Enter via Kestrel Junction without flight. Defer and return. No timer drains. Check all viewer alternatives and no death on the shore. Test an old Canyon save.
2. Test all seven expiry positions and both sides of the deadline. Check runner attribution. Reach all three dock outcomes in both modes. Save during the final lock, reload twice and verify a single reward. Confirm C03 shows one intact ferry and a persistent dent.
3. Cross each dock result with food and record. Verify the clinic condition, correct groceries, readable times and no missing investigation. Confirm Felix is never in two places.
4. Exercise all interview variants, the wrong sleeve, both pilot locations, requesting a clip and accepting refusal. Confirm Longstrike remains friendly even near a patrol. Reload after returning the tool. No second tool.
5. Test the unsafe draft correction. On both channels check captions, radio, journal, signage and bystander lines for disclosure. Never play raw tape. Verify M006.warningMode affects only the relevant later checks.
6. Run the 24 combinations in Tests.txt in actual game builds before marking them accepted. Validate subtitle-only, no color, skip, no audio, mobility, reduced motion, pause, death, travel, reconnect and post-campaign replay. Ensure the delayed event queue releases Felix and Cal.
7. Capture gameplay at the dock, winch and KMRV. Record frame time, collision, unbound actors and the save diff. Keep imported, implemented, compiled and playtested statuses separate. No paid calls or asset purchases are needed for rehearsal.


## Script verification

The graph test covers the defined transitions and branch combinations before engine import. The following result concerns the text simulation only.

~~~
PASS • 61 nodes • 86 transitions • 167 reachable scene lines • 32 supplemental cues • 676 distinct node/state pairs • 7 forced expiry sites • 24 outcome/mode combinations
assist / braced / food / private
assist / braced / food / public
assist / braced / record / private
assist / braced / record / public
assist / cargo / food / private
assist / cargo / food / public
assist / cargo / record / private
assist / cargo / record / public
assist / timeout / food / private
assist / timeout / food / public
assist / timeout / record / private
assist / timeout / record / public
timed / braced / food / private
timed / braced / food / public
timed / braced / record / private
timed / braced / record / public
timed / cargo / food / private
timed / cargo / food / public
timed / cargo / record / private
timed / cargo / record / public
timed / timeout / food / private
timed / timeout / food / public
timed / timeout / record / private
timed / timeout / record / public
~~~
