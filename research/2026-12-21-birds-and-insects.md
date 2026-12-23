# Birds and insects: bodies, colours and motion as numbers

## Question

What are the body plans, proportions, colours and movements of real bird and insect species, as numbers a programmer can build solid procedural models from?

## What it decides

- One body plan per species group, not one shape recoloured: proportions, wing outline, feather counts, toes, colours by region.
- The wing motion of each: beat rate, stroke size, folding on the upstroke, phase between wing pairs, flap and glide pattern.
- Head, take-off, landing and resting behaviour, and when each animal is out.

## Method

Web search, then pages opened with a page reader. 89 sources are cited: 24 grade A, 56 grade B, 9 grade C.

- The page reader answers questions about a page through a small model, so nearly every source is marked "partial". The text of these was also read directly: hedenstrom-2006, wingbeat-dataset-2022, gupta-2024, sridhar-2021, kang-2019-monarch, monarch-abdomen-2020, le-roy-2021, rudolph-1976, calvert-1992, wan-2015. Numbers from other grade A papers were not checked against the paper's own text.
- Papers marked "summary" with grade B were read as the abstract only, through PubMed or a library page. Their claims are never rated above medium.
- Claims resting only on encyclopedia or museum pages are kept at medium even where two agree, because such pages copy each other.
- "Derived" in a claim means computed here from the cited numbers.
- Journal of Experimental Biology full texts, All About Birds and several library sites refused the reader. They were not worked around.

## Claims

### Birds: rules shared by all body plans

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C1 | "Wing chord" in bird tables is the FOLDED wing, wrist to tip of the longest primary. It is not the front-to-back width of the wing. Use it as the length of the folded wing on a perched bird. | bird-measurement-wiki | medium |
| C2 | "Length" in bird tables is bill tip to tail tip with the neck stretched, so a perched bird is shorter than its length. | bird-measurement-wiki | medium |
| C3 | Primaries: 9-11 in most birds, 10 (some 9) in songbirds. Secondaries: 6 in hummingbirds to 40 in albatrosses. Tail feathers: usually 12 in 6 pairs. | flight-feather-wiki | medium |
| C4 | Secondaries stay close together; primaries can separate and turn one by one. Notched outer primaries open gaps at the tip in large soaring birds. A small thumb feather group (alula) sits at the wrist. | flight-feather-wiki | medium |
| C5 | At least one layer of coverts above and below hides the bases of all flight and tail feathers. | flight-feather-wiki | medium |
| C6 | Toes: 3 forward, 1 back in songbirds, eagles and hawks; 2 forward (2, 3), 2 back (1, 4) in parrots and toucans. | dactyly-wiki, toucan-wiki, parrot-wiki | medium |
| C7 | Wing classes: short broad low aspect ratio (songbirds); broad, cambered, slotted (vultures, eagles); long narrow (seabirds, falcons, swallows). | stanford-wing-shapes, bird-flight-wiki | medium |
| C8 | Aspect ratios computed from measured span and area: pigeon 6.5, barn owl 6.5, frigatebird 11.9; robin measured 4.7-4.9. | wingbeat-dataset-2022, hedenstrom-2006 | high |

### Birds: bodies, species by species

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C9 | Scarlet macaw: 84-89 cm long, 1.0-1.2 kg, long pointed graduated tail. | scarlet-macaw-wiki, scarlet-macaw-adw | medium |
| C10 | Scarlet macaw wingspan 100-120 cm (popular pages only). | macaw-span-search | low |
| C11 | Scarlet macaw colours: scarlet head, body and tail; yellow band of greater upper coverts; dark blue flight feathers and tail tips; light blue rump and tail coverts; underside of flight and tail feathers dark red with a gold sheen. | scarlet-macaw-wiki, scarlet-macaw-adw | medium |
| C12 | Scarlet macaw face: bare white skin with tiny white feathers, pale yellow eye (dark in young), upper bill pale horn, lower bill black, feet black. | scarlet-macaw-wiki, scarlet-macaw-adw | medium |
| C13 | Parrot build: upright stance, upper bill hinged on the skull and curved down to a point, climbs with the bill as a third limb, walks with a roll. | parrot-wiki | medium |
| C14 | Toco toucan: 56-61 cm long, 540-760 g, folded wing 22-26 cm, tail 14.1-17.9 cm, tarsus 4.8-6.5 cm. | toco-wiki, toco-adw | medium |
| C15 | Toco bill length: male 173-215 mm (mean 200), female 158-202 mm (mean 179); about one third of length, about one twentieth of mass. | toco-wiki, toco-adw | medium |
| C16 | Toco wingspan is about the distance bill tip to tail tip, so roughly 55-60 cm (derived from a general toucan statement). The wings look too small for the bird. | toucan-wiki | low |
| C17 | Toco colours: black body, white throat and upper breast, white rump, red under-tail coverts, orange-yellow bare skin round the eye with a thin blue ring; bill yellow-orange, reddest on the ridge, black at the base, large black oval at the tip. | toco-wiki | medium |
| C18 | Toucan sleep pose: bill laid on the back and tail folded forward over it, making a ball of feathers. The tail base has ball joints that let it snap forward. | toucan-wiki | medium |
| C19 | Great hornbill: 95-130 cm long, span 151-178 cm, 2-4 kg (male mean 3.0, female 2.59). | great-hornbill-wiki, great-hornbill-adw | medium |
| C20 | Great hornbill casque: hollow, yellow and black, U-shaped from the front, concave on top with two side ridges; bill strongly curved. Male eye red, female eye white-blue; long eyelashes. | great-hornbill-wiki, great-hornbill-adw, hornbill-wiki | medium |
| C21 | Great hornbill colours: black face, white neck, black wings, white tail with one black band near the tip; white parts stained yellow by preen oil. | great-hornbill-adw | medium |
| C22 | Great hornbill wing: white trailing edge and a broad white bar through the middle. | great-hornbill-wingbars-search | low |
| C23 | Harpy eagle: 86.5-107 cm long, span 176-224 cm, folded wing 54-63 cm, tail 37-42 cm, tarsus 11.4-13 cm, culmen 4.2-6.5 cm, hind claw 8.6 cm (male) to 12.3 cm (female). Female 6-9 kg, male 4-6 kg. | harpy-wiki | medium |
| C24 | Harpy eagle colours: pale grey head with a double crest that can be raised, slate-black back and breast band, white underparts, black-striped feathered legs, black tail with three grey bands, black bill, yellow toes. Wings broad and short for the body. | harpy-wiki | medium |
| C25 | African fish eagle: 63-75 cm long, span 2.0 m (male) to 2.4 m (female), 2.0-2.5 and 3.2-3.6 kg. White head, breast and tail; brown body; black wings; yellow bill with a black tip; dark brown eye. | fish-eagle-wiki | medium |
| C26 | Turkey vulture: 62-81 cm long, span 1.5-2.0 m, 0.8-2.4 kg. Brown-black body and wing linings, silver-grey flight feathers below, small bare red head, ivory hooked bill with see-through nostrils, pink legs, long slim tail. | turkey-vulture-wiki | medium |
| C27 | Great egret: 80-104 cm long, stands to 1 m, span 131-170 cm, 0.7-1.5 kg. All white, yellow bill with the gape running behind the eye, black legs and feet. | great-egret-wiki | medium |
| C28 | Heron build: 20-21 neck vertebrae with a sharp S-kink, 10-11 primaries, 15-20 secondaries, 12 tail feathers, lower leg bare, long toes 3 forward and 1 back. | heron-wiki | medium |
| C29 | European robin: 12.5-14 cm long, span 20-22 cm, 16-22 g. Orange face and breast edged blue-grey, brown above, whitish belly, brown legs, black bill and eye; young are spotted with no orange. | european-robin-wiki | medium |
| C30 | Robin wing measured: half span 11.0-11.3 cm, both wings 104 cm2, mean chord 4.6-4.7 cm, aspect ratio 4.7-4.9, loading 15.4-15.8 N/m2. | hedenstrom-2006 | high |
| C31 | Ruby-throated hummingbird: 7-9 cm long, 2-6 g, straight thin bill up to 2 cm, middle toe about 0.6 cm. Metallic green above, grey-white below, near-black wings; male ruby throat with a black upper edge and forked black tail; female white throat and white-tipped outer tail feathers. | ruby-throat-wiki | medium |
| C32 | Hummingbird wing measured (female ruby-throat, 3.41 g): wing 44.7 mm, mean chord 11.7 mm, one wing 568 mm2, span 110.8 mm (derived aspect ratio: about 7 from the two wings alone, about 11 from the full span). | song-2014-hummingbird | high |
| C33 | Hummingbirds have 10 primaries and 10 (not 12) tail feathers. | hummingbird-pterylosis-search | low |
| C34 | Throat patch colour is structural: it flashes or goes dark as the angle to light and eye changes. | hummingbird-wiki | medium |

### Birds: wing motion

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C35 | Robin: 14.1-15.5 Hz, the same at every speed from 4 to 9 m/s. | hedenstrom-2006 | high |
| C36 | Robin wing on the upstroke is folded to 0.33 (at 4 m/s) to 0.49 (at 9 m/s) of its downstroke span. Downstroke takes 0.44-0.49 of the beat. Tip travels 0.10 m at 4 m/s and 0.14 m at 9 m/s. | hedenstrom-2006 | high |
| C37 | Pigeon in the wild 5.2 +/- 0.5 Hz (456 g); barn owl 4.4 +/- 0.4 Hz (296 g); frigatebird 2.6 +/- 0.2 Hz (1.1 kg). One bird varies its frequency only by about 2-10%. | wingbeat-dataset-2022 | high |
| C38 | Golden and bald eagles flap at 2.2-2.8 Hz, for 2-38% of their flying time, at about 10 m/s. Flapping is on or off, never half. | gupta-2024 | high |
| C39 | Among similar birds, wingbeat frequency falls about as mass to the power -1/6. | pennycuick-1996 | medium |
| C40 | Great egret: about 2 beats per second at about 11 m/s (popular page, no measurement shown). | egret-azhighways | low |
| C41 | Hovering ruby-throat: 42 Hz, stroke 114 degrees, stroke plane 12 degrees from level. | song-2014-hummingbird | high |
| C42 | Hummingbird frequency hardly changes from hover to 12 m/s; body tilt and stroke plane change instead. The wing stays 93% extended on the upstroke. | tobalske-2007 | medium |
| C43 | Pigeon-like cruise: stroke plane near vertical, wing flexed on the upstroke; near hover the wing stays more extended. | parslew-2015 | high |
| C44 | Joint ranges per beat in steep climbing flight (chukar): shoulder 102, elbow 91, wrist 90 degrees. | baier-2013 | high |
| C45 | Slow-flight upstroke has two styles: pointed wings (dove) flick the tips back; rounded wings (finch) fold in to the body. | crandell-tobalske-2015 | medium |
| C46 | As speed rises, the body levels out, the stroke plane changes and the tail closes; the beat rate stays. | tobalske-dial-1996 | medium |
| C47 | Small songbirds bound: a burst of flaps, then wings shut and a ballistic arc. The limit is about 0.3 kg. Faster flight means less time flapping. | tobalske-2010, tobalske-1999 | medium |
| C48 | Toco toucan: heavy flaps alternate with glides, so the path rises and falls. Hops between branches. | toco-wiki | medium |
| C49 | Great hornbill: a few stiff loud flaps, then a glide with the finger feathers spread and curled up. The air through the wing is audible far off. | great-hornbill-wiki, great-hornbill-adw | medium |
| C50 | Turkey vulture: wings in a shallow V, tips from side to side, very seldom flaps. | turkey-vulture-wiki, mallon-2016 | medium |
| C51 | Turkey vulture airspeed: median 10.45 m/s, range 8.2-13.2 m/s. | rader-hedrick-2024 | high |
| C52 | Turkey vulture least sinking speed about 0.6 m/s; black vulture about 0.8 m/s. | stanford-soaring | medium |
| C53 | Black vulture glide angle 4.8-7.9 degrees, which is a glide ratio of about 12 to 7 (derived). | parrott-1970 | low |
| C54 | Egret flies with the neck folded and legs trailing straight behind, and walks with the neck out. | great-egret-wiki, heron-wiki | medium |
| C55 | A tilt of about 20 degrees or more is what golden eagle observers call banking. No turn radius was found. | sur-2017 | high |

### Birds: head, take-off, landing, rest

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C56 | The head does not turn smoothly. In a turning lovebird it snaps by a median 28 degrees (up to 60) in about 30 ms, then holds still in space. | kress-2015 | high |
| C57 | In a pigeon 90 degree turn (0.63 s, 2.2-4.5 m/s) the head snaps 5-30 degrees in 4-30 ms in about 63% of beats and is steady between; the body turns smoothly. | ros-biewener-2017 | high |
| C58 | Take-off is a jump: the legs give 94-95% of the speed at lift-off in finch and dove. Lift-off falls at the start of the first downstroke. The first beat makes about 60% of the lift of later beats. | provini-2012 | medium |
| C59 | In pigeons on short perch-to-perch flights the wings do most of the accelerating and the legs one quarter; beat rate and stroke size are largest in the first beats and then fall. | berg-biewener-2010 | medium |
| C60 | Pigeon stroke plane: -60 rising to -47 degrees in take-off, -1 rising to +17 degrees in landing. Body, wings and tail go from more level to nearly upright for landing. | berg-biewener-2010 | medium |
| C61 | Finch and dove touch down at about 1 m/s. The last four beats make about twice the force of the first three; peak leg force is about half that of take-off. | provini-2014 | medium |
| C62 | Parrotlet, 80 cm perch to perch: about 20 Hz, stroke 142 degrees, 1.7 m/s. Drag is the main brake; lift gives a quarter to a third. | chin-lentink-2019 | high |
| C63 | Large birds come in below the perch and swing up to lose speed. They need a run, wind or a drop to take off; small birds jump. | bird-flight-wiki | medium |
| C64 | Songbird on the ground: hops low, stops, stands up, flicks wings and tail. | robin-behaviour-search | low |
| C65 | Hummingbirds do not walk or hop; they shuffle sideways; three toes forward, one back; feet tucked up in flight. | hummingbird-wiki | medium |
| C66 | Vultures stand with wings spread to the sun, more often after damp nights; they walk with an ungainly hop. | turkey-vulture-wiki | medium |

### Insects: rules shared by body plans

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C67 | Main veins: costa, subcosta, radius (strongest), media, cubitus, anal. Heavy veins crowd the leading edge. Wings twist 10-20 degrees along their length in the stroke. | insect-wing-wiki | medium |
| C68 | Butterfly: forewing with thick leading veins, rounder hindwing; the pair is not hooked but overlaps and moves as one. Clubbed antennae. Nymphalids, the monarch among them, stand on four legs. | butterfly-wiki | medium |
| C69 | Colour: black, brown and yellow are pigment. Blue and shimmering colours are structural and change with angle. Dragonfly green is structural blue over yellow pigment. | butterfly-wiki, dragonfly-wiki | medium |
| C70 | Rest: most butterflies hold the wings shut upright; dragonflies flat out to the sides; most damselflies shut over the abdomen; cicadas roof-like over the body. | butterfly-wiki, dragonfly-wiki, damselfly-wiki, cicada-wiki | medium |

### Butterflies

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C71 | Monarch: span 8.9-10.2 cm; tawny orange, black veins and margin, two rows of small white dots in the margin; underside of the hindwing and forewing tip paler yellow-brown. | monarch-wiki | medium |
| C72 | Monarch wing measured: forewing 52-54 mm; one forewing pair 15-22 cm2 and hindwing pair 12-18 cm2 as tabled; overlapped total 22-34 cm2; aspect ratio about 4; weight about 0.56 g with markers. | sridhar-2021 | high |
| C73 | Monarch: 9.9-10.9 Hz. Each wing swings through about 120-142 degrees (half-range 60-71). Speed 0.8-1.9 m/s in climbs of 11-24 degrees. | sridhar-2021, kang-2019-monarch | high |
| C74 | Monarch body bobs once per beat (6.6 mm amplitude) about a quarter beat out of step with the wings, and the abdomen swings at the same rate. | kang-2019-monarch, monarch-abdomen-2020 | high |
| C75 | Monarch cannot fly with a thorax below 12.7-16 C (mean 14.35). Basking takes it past that in under a minute. A cloud over basking monarchs makes them take off in crowds. | calvert-1992 | high |
| C76 | Blue morpho (peleides): span 12.7-20 cm; blue only on the upper side; black margin with white spots, wider in the female; underside brown with eyespots. | morpho-peleides-wiki | medium |
| C77 | Morphos in climbing flight: 6.1-6.5 Hz, stroke 114-128 degrees, body pitched 44-67 degrees, 1.3-1.6 m/s, rising 0.11-0.18 m and going forward 0.15 m on each beat. | le-roy-2022 | high |
| C78 | Canopy morphos glide for about half of the flight, understory ones less. Glide angle 7 +/- 2 and 11 +/- 1 degrees. | le-roy-2021 | high |
| C79 | Neotropical butterflies, 37 species: mean 11 Hz and 103 degrees. | dudley-1990 | low |
| C80 | Butterflies vary the stroke from beat to beat: wings may clap at the top or not, upstroke may push or idle. | srygley-thomas-2002 | medium |
| C81 | Swallowtail (machaon): span 65-86 mm; yellow with black vein marks; one tail per hindwing; one red and six blue spots by each tail; fast strong flight, hovers at flowers. | papilio-machaon-wiki, swallowtail-wiki | medium |
| C82 | Owl butterfly: span 10-17 cm (sources differ); grey-blue flush above, bark-like mottling below with one large eyespot on each hindwing. | caligo-eurilochus-wiki, caligo-uwi-search, caligo-learnbutterflies, caligo-flmnh | medium |
| C83 | Owl butterfly: rests wings shut on thin trunks 1-2 m up by day; near dusk makes slow, audible flights of a few metres and often misses its grip on landing. | caligo-learnbutterflies, caligo-flmnh | medium |
| C84 | Cloudless sulphur: span 4.8-6.5 cm; male plain yellow, female lemon to white with dark edge spots; open sunny ground. | phoebis-sennae-wiki | medium |

### Dragonflies and damselflies

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C85 | Dragonfly: 10 abdominal segments, hindwing broader than forewing at the base, a joint in the leading edge (nodus), a small thick cell near the wingtip (pterostigma), very large eyes of about 24,000 facets, very short antennae. It cannot walk. | dragonfly-wiki | medium |
| C86 | Globe skimmer: body 4.5 cm, span 7.2-8.4 cm, 0.34 g; one forewing 336 mm2, one hindwing 383 mm2. Golden thorax, clear wings, red-brown eyes. | pantala-wiki, pantala-climb-2022 | medium |
| C87 | Globe skimmer climbing: 27-29 Hz, reported flap amplitude 61-65 degrees (fore) and 36-66 (hind; the paper does not say whether this is half of the swing or all of it), hindwing leading by 77-103 degrees, about 1 m/s. | pantala-climb-2022 | high |
| C88 | Dragonfly wing phase by task: about 180 degrees apart in hover and slow flight, hindwing leading by about 90 in fast flight, together for sudden moves. Hawkers reach 10-15 m/s and cruise at about 4.5. | dragonfly-wiki | medium |
| C89 | A dragonfly flies backwards at about 1 m/s by standing its body up to 85-95 degrees, at 27 Hz. | erythemis-backward-2018 | high |
| C90 | Dragonflies keep the stroke plane fixed to the body and pitch the whole body to change thrust. | wakeling-ellington-1997 | medium |
| C91 | Banded demoiselle: up to 48 mm long, hindwing to 36 mm; male metallic blue with a wide dark band from the nodus out; female metallic green with pale green wings; slow streams. | banded-demoiselle-wiki | medium |
| C92 | Banded demoiselle: 16 Hz, stroke about 140 degrees, stroke plane about 55 degrees, all four wings almost together and clapping above the back, which reads as a flutter. | rudolph-1976 | high |
| C93 | Dragonflies perch upright in the morning and raise the abdomen at the sun in heat; they whirr the wings to warm up. | dragonfly-wiki | medium |

### Beetle, bee, cicada, moth, firefly, fly

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C94 | Rhinoceros beetle: male 40-80 mm, female 35-60 mm, forked horn 7-32 mm, dark red-brown; hides in litter by day, on sap trunks at night, June to August. | allomyrina-wiki | medium |
| C95 | Rhinoceros beetle in flight: 65 mm, 6.8 g, hindwing 52 mm long and 18 mm wide, about 32 Hz, stroke about 158 degrees, wing covers held open. | allomyrina-flight | high |
| C96 | Beetle wing covers open first, then the hindwings unfold: about 0.28 s in all. Folding away takes about 2.7 s and needs the abdomen to tuck the wings in. | allomyrina-flight | high |
| C97 | Honeybee: 230 Hz, stroke only 91 degrees, wing 9.7 mm. Fruit fly about 200 Hz, 145-165 degrees. | altshuler-2005 | high |
| C98 | Honeybee flies with a 35 C inside temperature; forages best at 22-25 C air. | honeybee-wiki | medium |
| C99 | Cicada (Tibicen linnei): body 30.2 mm, 1.18 g, span 84.7 mm; forewing 35.0 x 9.3 mm (326 mm2), hindwing 19.9 x 9.6 mm (165 mm2), hooked together. | wan-2015 | high |
| C100 | Cicada flight: 47 Hz, 2.2 m/s, body pitched 49 degrees, forewing swings from -80 to +45 degrees with the hindwing about 15 degrees behind, body bob under 1/15 of its length. | wan-2015 | high |
| C101 | Cicada build: blunt head with eyes far apart, three ocelli, bristle antennae, clear wings; poor walker; sings in the hottest hours. | cicada-wiki | medium |
| C102 | Hawkmoth (Manduca sexta): span 9.5-12 cm, narrow wings, about 26 Hz, each half-stroke about 100 degrees; hovers at flowers at night. | manduca-wiki, manduca-flight | medium |
| C103 | Hawkmoth from hover to 5 m/s: stroke plane steepens, body lowers, mostly below 3 m/s and with no change of gait. The outer forewing twists more than the part joined to the hindwing. | willmott-ellington-1997 | medium |
| C104 | Firefly (Photinus pyralis): 9-19 mm, flat, black with yellow edges, pale head shield with a black dot ringed pink; lantern on the last three segments (male), second to last (female). | photinus-wiki | medium |
| C105 | Firefly flash: at dusk over long damp grass the male flies a J and lights up on the rise, yellow, every 5-7 s, sooner when warm. The female answers from the plants after 1-2 s. | photinus-wiki | medium |
| C106 | Flies go straight, then snap round in a banked turn: roll, counter-roll, slower yaw. | muijres-2015 | medium |
| C107 | Fruit fly turn: 93 +/- 27 degrees in 49 +/- 18 ms. | fly-saccade-search | low |

## Disagreements

- **Macaw tail:** more than half of the length (scarlet-macaw-wiki) or one third to one half (scarlet-macaw-adw). Half fits both within error.
- **Toco size:** 56 cm and 540 g (toco-wiki) or 61 cm and 592-760 g (toco-adw).
- **Great hornbill span:** 152 cm (great-hornbill-wiki) or 151-178 cm (great-hornbill-adw).
- **Hummingbird secondaries:** 6 (flight-feather-wiki) or 8-9 (hummingbird-pterylosis-search). Not settled.
- **Hummingbird beat rate:** measured hover 42-43 Hz (song-2014-hummingbird); encyclopedia pages give 52 and "up to 80" for the same species. Use 42-50 and keep 80 for display dives, if at all.
- **Legs or wings at take-off:** legs give about 94% of the speed at lift-off (provini-2012), but one quarter of the acceleration over the whole take-off flight (berg-biewener-2010). Both hold: the first is the instant of leaving the perch, the second the whole run of beats, in different species.
- **Butterfly temperature:** flight only above 27 C body temperature (butterfly-wiki) or from 12.7-16 C in monarchs (calvert-1992). The first is a general figure for flying well, the second a measured lower limit.
- **Morpho glide:** a glide angle of 7 degrees means a glide ratio of about 8, above the paper's own best lift to drag of 5.62 (le-roy-2021). A likely reason is that short glides also spend speed; this was not confirmed.
- **Owl butterfly span:** up to 17 cm (caligo-eurilochus-wiki) or 10-13.5 cm (caligo-uwi-search).
- **Beetle stroke plane:** allomyrina-flight gives 60 degrees tethered and 15 degrees elsewhere. No value is claimed.
- **Cicada beat rate:** 47 Hz measured (wan-2015); a table seen only in a search summary gives 25 Hz for another cicada.

## Gaps

Not found, and not filled from memory:

- **Macaw:** wingspan from a good source, beat rate, wing area, secondaries count.
- **Toco:** measured span, beat rate, bill depth and width.
- **Great hornbill:** toe layout, tail feather count, folded wing length, beat rate, and a good source for the white wing bars.
- **Harpy and fish eagle:** beat rate and glide ratio of their own (golden and bald eagle values stand in), and how many finger feathers separate.
- **Vultures:** the V angle in degrees, wing area and aspect ratio, and a glide ratio from an opened source.
- **Egret:** a measured beat rate and wing area.
- **All birds:** body angle on the perch, bill depth, how far the folded wings overlap and reach down the tail, how often a resting bird turns its head or preens, landing numbers for large birds.
- **Butterflies:** forewing to hindwing outline ratios, tail length, antenna and leg lengths; beat rate for swallowtail, sulphur and owl butterfly.
- **Bee, fly:** honeybee body length and flight speed; house fly anything.
- **Morphos:** the paper does not say if 114-128 degrees is one wing's full swing.
- **Hawkmoth:** adult colours and resting wing angle.
- **Firefly:** flash length in seconds and flight height.
- **Grasshopper:** not researched; the cicada takes that place. **Sandgrouse, crow:** not researched.
- **All insects:** wing angles at rest in degrees.
- **Colours** are words, not measured colour values.

## Conclusion

Four things separate the species more than colour does.

1. **Proportion.** Bill, neck and tail share of the length, and wing width against span. A robin (aspect ratio 4.7-4.9) and a pigeon (6.5) already differ clearly; a hummingbird is between 7 and 11, depending on whether the body width is counted.
2. **Beat rate, nearly constant for each bird.** Measured anchors: robin 14-15.5 Hz, pigeon 5.2, large eagles 2.2-2.8, hovering ruby-throat 42. The bird changes speed by body tilt, stroke size and pauses, not by beating faster.
3. **What the wing does on the upstroke.** Half folded in the robin, almost fully open in the hummingbird. A wing that swings as one stiff board is wrong for the robin and the pigeon, and nearly right only for the hummingbird.
4. **Pattern over seconds.** Bounding (small songbirds), flap then sink (toucan), flap then glide (hornbill), soar in a V and rock (vulture), steady slow beats (egret).

For species with no measured beat rate, scaling the pigeon by mass to the power -1/6 gives about 4.6 Hz for a 1 kg macaw, 5.1 Hz for a 0.54 kg toco and 3.8 Hz for a 3 kg hornbill. These are placeholders, not findings: the same rule gives 4.5 Hz for the frigatebird, which was measured at 2.6, so it runs high for long-winged birds.

For insects, the wing pair rule matters most: butterfly and cicada pairs move as one, dragonfly pairs move apart in phase, damselfly pairs nearly together with a clap. Butterfly bodies must bob on every beat.

## What changed
Built on 2026-12-21 and 22. Seven birds and thirteen insects each have a body plan, wing shape, beat and way of moving of their own (`game/src/birds.cpp`, `insects.cpp`, `shapes.h`).
The ledger holds 22 values; those with no source of grade A or B are marked `tuned` (egret, macaw, toucan, gull, vulture, swallowtail, owl, sulphur, grasshopper, firefly).
Weakest still: the gull, the evenness of the robin's orange, the firefly's lantern.
