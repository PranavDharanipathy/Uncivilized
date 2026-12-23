# The macaque body in numbers, and photographic rendering on Direct3D 11

## Question
A. What are the limb lengths, joint limits, grip, climbing and crouching numbers of a 7 kg macaque, and what rules follow for a simulated body that grips with four limbs?
B. Which rendering techniques give the largest step toward a photograph of a forest per millisecond on Direct3D 11 class hardware, at what published cost, and which design ideas of the GPUI interface framework transfer to a game?

## What it decides
- Segment lengths, reach and joint stops of the simulated limbs, and when the trunk has to help a reach.
- How grip strength follows from load, what a lean without a grip can and cannot hold, and how fast it then slides.
- Climbing posture on steep trunks: how close the hips stay, how flexed the limbs are, which limb pulls and which pushes, which limbs move together.
- Walk and gallop speeds and stance share, and how far the body lowers.
- The order in which to build the rendering features of a new top quality level, and what to leave out.
- How the interface is batched, cached and redrawn.

## Method
Searched with plain subject terms, then opened each source where the site allowed it. For 11 biology papers only the abstract was read, through PubMed, and for four more on a university publication page; those are graded B and marked "summary". PubMed is the source of those abstracts, and their DOI links are in the sources file.
Papers marked "partial" were read for the passages and tables used here, not end to end. Grade C sources were only seen in a search summary, and a claim that rests on them alone is low.
Rows that start with "Calculation" are arithmetic on cited numbers, done here. Scaling to 7 kg uses length proportional to mass^(1/3) and speed proportional to length^(1/2); real growth is not exactly isometric. Rows that start with "Inference" are a reading, not a measurement.
Looked for the opposite of the expected answers: water that does not lower friction, visibility buffers that lose, sharp shadows that look real, ambient occlusion that harms thin leaves.
What would change these conclusions: a full-text table of passive shoulder, elbow, wrist and forearm rotation in macaques; a filmed macaque climb with speed and body-to-trunk distance; millisecond timings of these passes on a current laptop graphics chip in a dense forest.

## Claims

### 1. Segment lengths and reach
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C1 | Humerus length is 14.56 cm in Macaca mulatta at an estimated 7.33 kg and 12.26 cm in M. fascicularis at an estimated 4.03 kg (masses were estimated from the humeral head, not weighed). | humeral-geometry-2012 | high |
| C2 | The forearm averaged 17 +/- 1 cm in five rhesus monkeys of 12 +/- 2 kg. | rhesus-reaching-2011 | high |
| C3 | Calculation: at 7 kg the forearm is about 14.2 cm, so shoulder to wrist is about 29 cm with a straight elbow. The hand comes on top; no measured hand length was found. | rhesus-reaching-2011, humeral-geometry-2012 | medium |
| C4 | A joint-centre model of a Japanese macaque of about 10 kg has thigh 16.3 cm, shank 18.2 cm, foot 7.4 cm, toes 4.5 cm; segment masses 0.557, 0.269, 0.080 and 0.021 kg; head-arms-trunk 8.184 kg and 48.2 cm. Centres of mass lie at 41, 40, 62, 50 and 52 percent of length. | oku-2021 | high |
| C5 | Its moments of inertia are thigh 1.61e-3, shank 7.01e-4, foot 5.49e-5, toes 6.26e-6 and head-arms-trunk 2.07e-2 kg m2. | oku-2021 | high |
| C6 | Calculation: scaled to 7 kg (factor 0.89) the thigh is 14.5 cm, shank 16.2 cm, foot 6.6 cm, toes 4.0 cm: hip to ankle 31 cm, hip to toe tip 41 cm as an absolute straight-line limit. | oku-2021 | medium |
| C7 | In four young rhesus and cynomolgus monkeys (mean 3.4 kg) the forelimb was 30.2 +/- 1.2 cm, the hindlimb 28.6 +/- 1.6 cm and skull base to rump 29.4 +/- 1.8 cm. | monkey-treadmill-2007 | high |
| C8 | Calculation: scaled to 7 kg (factor 1.27) that is forelimb 38 cm, hindlimb 36 cm, skull base to rump 37 cm. Fore and hind limbs are nearly equal in length, unlike a gibbon. | monkey-treadmill-2007 | medium |
| C9 | The leg in use is shorter than the leg laid out: hip to ball of the foot was 32 to 35 cm in Japanese macaques of 9.2 and 12.3 kg walking on two legs, and the effective rest length was 39 to 40 cm when skipping. | ogihara-2012, blickhan-skip-2024 | high |

### 2. Joint limits, and what the trunk adds
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C10 | Passive hip of free-ranging rhesus (mean 10.5 kg, anaesthetised): abduction 35 +/- 8 degrees, adduction 55 +/- 14, internal rotation 48 +/- 12, external rotation 51 +/- 11, flexion to extension range 137 +/- 13. | hammond-2017 | high |
| C11 | The hip reads 15 degrees at full flexion and 151 degrees at full extension. Inference: the thigh folds almost onto the belly but stops about 29 degrees short of a straight line with the trunk, so a macaque leg always works from a crouch. | hammond-2017 | medium |
| C12 | Restricted hip extension and high leg compliance enforce a crouched leg in macaques walking on two legs. | blickhan-crouch-2024 | high |
| C13 | Captive rhesus are stiffer: abduction 25 +/- 8 degrees, flexion to extension 118 +/- 11. | hammond-2017 | high |
| C14 | Hip abduction by kind of animal: macaques 24 to 27 degrees, baboons 18 to 31, capuchins 35 to 49, spider monkeys 62 to 70, gibbon 69 to 78. A macaque cannot straddle sideways as a gibbon or spider monkey can. | hammond-2014 | high |
| C15 | Hip external rotation: macaques 49 to 63 degrees, gibbon 61 to 70, spider monkeys 71 to 86. | hammond-2014 | high |
| C16 | The knees of a rhesus can be spread 35.8 +/- 4.0 cm apart at full abduction. Inference: this bounds the trunk width it can clasp with the thighs. | hammond-2017 | medium |
| C17 | In a free reach for food rhesus joints moved through: shoulder flexion 26 degrees, abduction 16, upper-arm rotation 46, elbow 41, forearm rotation 42; bringing it back, elbow 77 and forearm rotation 89. These are used ranges, not limits. | rhesus-reaching-2011 | high |
| C18 | The macaque shoulder is less mobile than that of brachiators, the gibbon being the most mobile of the primates simulated; the cranial angle of the socket explains 98 percent of the variation in where the range is centred. | shoulder-rom-2023 | high |
| C19 | Species differ in passive arm circumduction mostly in the raised and backward direction, and gibbons reach furthest. | chan-2008 | medium |
| C20 | A mobile shoulder is a matter of the whole girdle, not the ball joint alone: the bare shoulder joint of apes is less mobile than that of monkeys, and the chimpanzee shoulder blade tilts upward more in climbing. | chan-2007, thompson-2018 | high |
| C21 | In climbing, the largest shoulder flexion was 116 +/- 3 degrees going up and 120 +/- 3 down in a mangabey, a macaque-like monkey, and the largest elbow extension 125 and 128 degrees. Chimpanzees going down reached 140 and 160. | fannin-2023 | high |
| C22 | Inference from C21: a climbing monkey does not use a straight overhead arm. Full reach (elbow over about 130 degrees, upper arm above about 120) is an exceptional pose, not the working one. | fannin-2023 | medium |
| C23 | Trunk twist happens mostly in the lower thoracic spine; the total is similar to a human's, and the shoulder girdle, not the ribs, limits the upper thoracic part. | kinoshita-2023 | medium |
| C24 | Lumbar bending is resisted passively: in seated long-tailed macaques the flexed lumbar spine carries about half of the support, and one joint (L1 to L2) stops near 16 degrees of flexion. | gal-lumbar | low |
| C25 | Calculation: pitching or bending the trunk moves the shoulder by 2 L sin(angle/2), 17 percent of the hip-to-shoulder length L for each 10 degrees at small angles; twisting by an angle advances one shoulder by half the shoulder width times its sine and takes the other back by the same. | kinoshita-2023 | low |

### 3. Crossed limbs, forearm twist and body collision
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C26 | Apes, gibbons included, turn the forearm further than monkeys and have larger muscles for it. | forearm-rotation-2001 | medium |
| C27 | Hominoid wrists and forearms allow about 160 degrees of rotation. No macaque limit in degrees was found; the 89 +/- 16 degrees in C17 is only a lower bound. | hominoid-carpal | low |
| C28 | In people, passive twisting is the least stiff of the three lumbar movements, side bending the stiffest. No value for a monkey was found. | lumbar-stiffness-2022 | low |
| C29 | Limb collision is commonly done with one capsule per segment (humerus, forearm, thigh, shank) and one for the hand, given as radius and half height in bone space, with group and mask bits to skip neighbours. | vulkan-capsules | medium |
| C30 | Capsule against capsule is the closest distance between two line segments minus the two radii, which has a closed form; contact margins around a core segment keep it stable. | capsule-robot, gregorius-contacts | low |

### 4. Grip and friction
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C31 | Friction coefficient of climbers' fingers on an instrumented hold: sandstone 0.68 +/- 0.08, mica schist 0.63 +/- 0.09, cork 0.76 +/- 0.09, leather 0.77, rubber 0.84, Teflon 0.53. Cork is the nearest measured stand-in for dry bark. | rock-friction-2020 | high |
| C32 | On smooth acrylic a dry hand reaches 1.48 static, and 0.63 to 0.72 when chalked. | rock-friction-2020 | high |
| C33 | The friction of volar skin on wood, tested on humans and prosimians, rises as a fractional power of load, so the coefficient falls as the grip presses harder; in humans it is closer to proportional. The author judged the effect too small to make up for lacking claws on steep trunks. | cartmill-1979 | medium |
| C34 | Ridged primate skin regulates its own moisture: friction peaks at a steady hydration. A full water film would drop the coefficient to about 0.0015 (calculated), mixed contact is under 0.01, solid contact is of order 1. | ridges-2020 | high |
| C35 | A little moisture raises finger friction and an excess lowers it; wet skin grips a rough surface better than a smooth one, and the reverse is true dry. | ridges-2020, finger-moisture | high |
| C36 | Water does not always cost grip on rough rock: earlier tests reviewed there found no loss on wet rock, and on sandstone the paper's own damp and wet bare finger was no worse than the dry one, because the stone soaks the water up. | finger-moisture | high |
| C37 | Mean hand grasping force was 75 percent of body weight in marmosets and 101 percent in squirrel monkeys (two animals of each); two-handed pull reached several times body weight, with relative strength falling as body mass rises. | dickinson-2025 | high |
| C38 | Calculation: on a vertical trunk a 7 kg body weighs 68.7 N, so with a coefficient of 0.68 to 0.76 the inward forces of all limbs must add up to 90 to 101 N to hold it. Pressing in with less slides. | rock-friction-2020 | medium |
| C39 | Calculation: a body that leans on a slope of angle s slides at g (sin s - mu cos s), and on a vertical trunk at g - mu N / m. Leaning with N = 20 percent of weight and mu 0.7 gives 0.86 g: 4.1 m/s after 1 m. A lean without a clasp is nearly a fall. No measured slide of a primate on bark was found. | rock-friction-2020 | low |

### 5. Climbing
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C40 | On a vertical support both pairs of limbs drive the body up. Hindlimbs push (compression) and, in every species but the lorisids, give more of the drive; forelimbs mostly hang in tension. The split depends on body size. | hanna-2017 | medium |
| C41 | The Japanese macaque uses its forelimbs more for drive than the spider monkey, whose arms mainly keep the body close to the support. | hirasaki-2000 | medium |
| C42 | Long-tailed and Japanese macaques climb a pole with similar footfall orders; long-tailed macaques have forces and hindlimb excursions between those of Japanese macaques and spider monkeys. | hanna-macaque-2011 | medium |
| C43 | Macaques use a similar pattern of movement climbing and walking. | hirasaki-1996 | medium |
| C44 | Footfall order changes with slope. In bonobos on a 12 cm pole diagonal sequences fall from 94 percent on the level to 71 at 30 degrees and 6 at 90 degrees. On the vertical it is 44 percent pace (both limbs of one side together), 33 lateral sequence, 17 trot. | schoonaert-2016 | high |
| C45 | On slopes bonobos take shorter steps, more often, with a larger stance share, and no foot passes the hand (12 percent overstride on the level, none on slopes). All slopes from 30 degrees up behave alike rather than changing gradually. | schoonaert-2016 | high |
| C46 | As the pole steepens the hand grips round to the far side of it; the foot always holds it between big toe and the other toes. | schoonaert-2016 | high |
| C47 | The body lowers onto a steep branch. In wild true lemurs hip height at mid-step was 0.24 m on the level, 0.22 and 0.21 going up 30 and 60 degrees, and 0.18 and 0.16 going down. | stevens-2011 | high |
| C48 | Calculation: that is 92 and 88 percent of level height going up and 75 and 67 percent going down. | stevens-2011 | medium |
| C49 | In the same animals the elbow at mid-step closed from 110 to 99 and 90 degrees going up 30 and 60 degrees; the knee went from 104 to 88 and 81 going up, and to 63 and 53 going down. | stevens-2011 | high |
| C50 | Calculation: hands and feet a height h apart with the centre of mass a distance d from the trunk need an arm pull of m g d / h. At d 15 cm and h 40 cm it is 26 N, at d 8 cm 14 N. This is why the hips stay close, and it matches forelimbs in tension. | hanna-2017 | medium |
| C51 | In wild snub-nosed monkeys, females climb with extended elbows or in pulses, the much larger males with flexed elbows on thin trees or trunks with handholds; limb excursions are clearly larger than in Japanese macaques. | isler-2006 | medium |
| C52 | Climbing costs about as much as walking for primates under 0.5 kg and nearly double for larger ones. | hanna-energetics-2011 | high |
| C53 | Going down is slower and lower: head-first descents of arboreal mammals are 30 to 43 percent slower than climbs, sideways and tail-first ones 17 to 46 percent slower. Stance share rises by about 4 percent in head-first and sideways descents, not tail-first. Large lemurs come down tail first in over 80 percent of descents; most larger South American monkeys come down sideways in over 70 percent. | descent-2026 | high |
| C54 | Wild long-tailed macaques do at least 70 percent of their travel along continuous supports and 14 to 25 percent clambering across several. | cant-1988 | medium |

### 6. Walking low
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C55 | Walking monkeys of 3.4 kg spend 62 percent of the stride in stance at 0.45 m/s, 58 at 0.67 and 53 at 0.89 m/s, and gallop or bound above about 1.0 m/s. | monkey-treadmill-2007 | high |
| C56 | Stride length grows from about 39 cm to 56 cm over those speeds, at 1.2 to 1.9 strides per second; swing lasts 0.33 to 0.29 s. | monkey-treadmill-2007 | high |
| C57 | In swing the wrist clears the ground by about 4 cm and the ankle by about 9 cm. | monkey-treadmill-2007 | high |
| C58 | Calculation: at 7 kg the change from walk to gallop falls near 1.1 m/s and strides are about 1.27 times longer. | monkey-treadmill-2007 | medium |
| C59 | On a branch monkeys crouch: more flexed elbow that yields under load, longer reach forward, longer contact, less bobbing and lower peak force. This was filmed in five Old World monkey species. | schmitt-1999, schmitt-1994 | high |
| C60 | Japanese macaques on a pole lower their highest hip position and lift hands and feet less than on the ground. | higurashi-2021 | medium |
| C61 | Ethograms define a crouch as head on or near the floor with the front limbs bent, and freezing as rigid and motionless but for slight head movement. No macaque stalking or creeping gait was found. | monkey-ethogram | low |

### 7. Geometry: getting a forest on the screen
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C62 | GPU-driven rendering was shown on a DirectX 11 path without multi-draw: two indirect instanced draws for the whole view, using 64-vertex clusters. 250,000 moving objects with 1 GB of mesh data at 1080p on Xbox One took 2.3 ms of GPU and 0.2 ms of one CPU core. | gpu-driven-2015 | high |
| C63 | Its two-pass occlusion tests everything against last frame's depth pyramid, draws, rebuilds the pyramid, then retests only what was rejected. The culling itself cost under 0.7 ms and the pyramid 0.06 ms. | gpu-driven-2015 | high |
| C64 | Culling clusters and triangles removed 20 to 40 percent of the triangles in the main view and 30 to 80 percent in shadow maps in a shipped engine, but the time saved in the main view was small, under 10 percent of geometry rendering. | gpu-driven-2015 | high |
| C65 | In Direct3D 11 one DrawIndexedInstancedIndirect call draws one argument record; there is no count buffer and no multi-draw. | ms-indirect | high |
| C66 | Feature level 11_0 has compute shader 5.0, 8 writable views and typed reads from three formats only. Min/max samplers, conservative raster and ordered views are not guaranteed; mesh shaders and variable rate shading are Direct3D 12 only. | ms-feature-levels | high |
| C67 | A visibility buffer beats a G-buffer mostly at high sample counts and on chips with large caches; in the scene with small triangles, chips with the smallest caches never gained. | burns-hunt-2013 | high |
| C68 | Nanite drew about 25 million triangles in about 4.5 ms (2.5 visibility, 2 material) at roughly 2496 x 1404, but its authors call it "not great with aggregates": grass, leaves and hair. | nanite-2021 | high |
| C69 | For foliage the same engine advises real geometry over masked cards, since masking causes overdraw and a costly mask test, and turns to voxel bricks at a distance. | nanite-foliage | high |

### 8. Light
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C70 | GTAO matches ray-traced ambient occlusion in 0.5 ms at 1080p on PS4, and gets near-field multi-bounce from a cubic fit on albedo and occlusion. | gtao-2016 | high |
| C71 | XeGTAO at High, 1080p: 0.56 ms on an RTX 2060, about 2.2 ms on a GTX 1050, 2.39 ms on the integrated chip of an i7-1195G7. Medium costs about two thirds of High, Low two thirds of Medium, bent normals add 25 percent. Thin occluders come out too dark. | xegtao | high |
| C72 | Storing occlusion as a bit mask instead of one horizon handles thin objects and costs 0.01 to 0.02 ms more than GTAO on an RTX 2080 at 1080p. | bitmask-2023 | high |
| C73 | The same pass returns one bounce of screen-space coloured light: 1.07 ms at half resolution, 1.23 ms for a small radius at full resolution and up to 4.33 ms for 32 samples (RTX 2080, 1080p). | bitmask-2023 | high |
| C74 | The Hillaire sky costs 0.31 ms in all on a GTX 1080 at 1280 x 720: tables 0.17 ms, on-screen pass 0.14. A 32 x 32 x 32 aerial perspective volume is 0.04 ms of it. Adding shadowed light shafts raises it to 1.0 ms. | hillaire-2020 | high |
| C75 | Froxel fog with light shafts cost 1.1 ms on consoles of 2014 with a 160 x 90 x 64 volume, whatever the screen resolution; doubled resolution 1.6 ms. Leaf shadows make it flicker unless the shadow map is blurred down first. | wronski-2014 | high |
| C76 | Volumetric clouds: 1.60 ms at 1080p on Xbox One at half resolution, and 22 ms cut to 1.2 ms on PS4 by reprojection, adaptive steps and skipping hidden sky. | frostbite-sky-2016, nubis-2017 | high |
| C77 | Contact shadows march the depth buffer toward the light to add what shadow maps miss; 0.5 to 1.3 ms at 1080p on a base PS4. | hdrp-contact, bend-shadows | high |
| C78 | Percentage-closer soft shadows widen the penumbra with the distance to the blocker. The original used 36 search and 64 filter samples at 75 frames per second at 640 x 480 on a GeForce 7800 GTX; no modern 1080p figure was found. | pcss-2005 | high |
| C79 | Stochastic screen-space reflections use a depth pyramid, more rays on smoother surfaces, a denoiser and an environment fallback. AMD's version needs Direct3D 12 or Vulkan, with no cost given. | sssr-manual | high |

### 9. Materials and antialiasing
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C80 | Crysis lit leaves from behind with a thickness map: view-to-light alignment to the fourth power, blended with a wrapped back-face term, times map and shadow. No cost was published. | gems3-vegetation | high |
| C81 | A clear coat is a second GGX lobe with Kelemen visibility 1 / (4 (l.h)^2) and Schlick Fresnel; the base loses 1 - Fc and its F0 is corrected for the coat. | filament | high |
| C82 | Calculation: a water film (index 1.33) has F0 0.02 where the default coat (index 1.5) has 0.04, so a wet leaf needs half the default coat strength at normal incidence. | filament | medium |
| C83 | Widening GGX roughness by the change of the normal across a pixel stops sparkle: 0.5 ms at 8K on a Vega 56, about 0.1 ms for the simple form. It does nothing for leaf edges. | tokuyoshi-2019 | high |
| C84 | Calculation: 8K has 16 times the pixels of 1080p, so that is about 0.03 ms and under 0.01 ms at 1080p. | tokuyoshi-2019 | medium |
| C85 | LEAN mapping keeps glints in mip levels for a cost of 1570 to 1540 frames per second on a Radeon HD 5870 at 1600 x 1200; Toksvig does a simpler version from the length of the averaged normal. | lean-2010, toksvig | high |
| C86 | Temporal antialiasing in INSIDE cost 1.7 ms at 1080p on Xbox One, with 16 Halton (2,3) jitters, motion vectors and clipping to the 3 x 3 neighbourhood. | playdead-taa | high |
| C87 | History should be clipped, not clamped, to the neighbourhood, in YCoCg and weighted by inverse brightness; a box of mean +/- 1 standard deviation rejects ghosts better than min and max. Wider boxes flicker less and ghost more. Features so thin that some jittered samples miss them still flicker, which matters for twigs and leaf edges. | karis-taa, salvi-2016 | high |
| C88 | FSR 2 upscaling to 1080p at 1.5x costs 0.2 ms on an RX 7900 XTX, 0.6 on an RX 5700 XT, 1.0 on a Vega 56 and 1.3 on an RX 590. The official version needs shader model 6.2 on Direct3D 12 or Vulkan; textures need a mip bias of -1.58 and see-through things a reactive mask. | fsr2-manual | high |

### 10. Camera, and what looks real
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C89 | In controlled tests people judged images more real when shadows were softer (first clearly at a penumbra near 5 degrees against 0.4) and when surfaces were rougher. More objects, more shapes and more lights made no significant difference. The result held for photographs and for computer images. | rademacher-2002 | high |
| C90 | People struggle to tell a rendered object from a real one when it is lit by light captured from the photograph it is placed in. | captured-light-2024 | medium |
| C91 | Automatic exposure from a 256-bin histogram of log luminance, built in 16 x 16 compute groups without the black bin, adapts by a fraction of the gap each frame. | bruop-exposure | medium |
| C92 | Bloom without a threshold: a 13-tap downsample over five or six mips, a 3 x 3 tent on the way up, mixed in at 3 to 15 percent. | learnopengl-bloom | medium |
| C93 | Khronos PBR Neutral keeps base colours of 0.08 to 0.8 exactly and is not meant to look like film. | khronos-neutral | high |
| C94 | Curves applied to each colour channel shift the hue of bright colours toward unnatural primaries and secondaries. AgX first draws the primaries inward and gives a smoother path to white; the popular ACES fit oversaturates brights. | darktable-agx, narkowicz-aces | high |

### 11. GPUI
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C95 | GPUI mixes immediate and retained modes: state lives in views, and each view builds a throwaway element tree when its state says it changed. | gpui-readme | high |
| C96 | Everything is drawn from a handful of primitives, each with its own shader and one instanced draw per batch. Rounded boxes are signed distance functions and box shadows a closed-form blur with four samples. | gpui-videogame | high |
| C97 | Glyphs are rasterised once by the system, at up to 16 sub-pixel positions, into an alpha atlas; shaped lines are cached and dropped when a frame does not use them. | gpui-videogame | high |
| C98 | On Windows GPUI moved from Vulkan to Direct3D 11 with HLSL, for reach and lower memory, with DirectWrite for glyphs and one multisampled texture for paths. | gpui-windows | high |
| C99 | Elements live in a bump arena that is emptied in bulk; the aim was a full redraw within 4 ms on an M1. | gpui-arena | high |
| C100 | A cached view replays its stored slice of the last frame when its bounds, clip and text style are unchanged and it was not marked dirty. | gpui-view-source | high |
| C101 | Putting the kind of primitive into the draw order cut batches from 20 to 4 a frame; drawing opaque things first with depth cut GPU time 47 to 70 percent. | gpui-2026-11 | high |
| C102 | Animations that only change a transform, without rebuilding the view, cut processor use from 21 to 6 percent. | gpui-2026-11 | high |

## Disagreements
- **Thigh length.** The joint-centre model has 16.3 cm at about 10 kg (C4); measured on the outside of living rhesus it was 18.9 cm at 10.2 kg and 20.6 cm at 10.5 kg (hammond-2017). Different end points and species. Use the model lengths for joint-to-joint bones.
- **Whole-limb scaling.** Limb lengths scaled up from 3.4 kg animals give a 36 cm hindlimb at 7 kg (C8); scaled down from the 10 kg model it is 31 cm to the ankle and 41 cm to the toes (C6). They agree only if the first measure ends partway along the foot, which its text does not settle.
- **Wet skin.** A water film can nearly abolish friction (C34), yet earlier tests on wet rough rock found no loss (C36). Roughness explains it: ridges and grain break the film. Wet smooth bark or algae should be treated as slippery, wet coarse bark only a little.
- **Who has the mobile shoulder.** Simulated shoulders are most mobile in gibbons (C18), and living gibbons circle the arm furthest (C19), yet measured on specimens the bare ape joint is less mobile than a monkey's (C20). The girdle makes the difference, so model the shoulder blade, not only a ball joint.
- **Hip abduction.** Free-ranging rhesus reach 35 degrees, captive ones 25 (C10, C13). The wild value fits a wild animal.
- **Who pulls.** Forelimbs mainly keep the body close in spider monkeys but drive more in Japanese macaques (C41), while across eight species hindlimbs give more of the drive (C40). Both can hold: more than a spider monkey, still less than its own legs.
- **Triangles against masked cards.** The classic advice is masked cards; the current advice for cluster renderers is geometry (C69). That advice is for that engine, not for hardware raster of tiny leaves, where small triangles also cost.
- **Contact shadow limits.** One documentation page says both that one light and that 24 lights can cast them (hdrp-contact).
- **Tone curve.** Neutral mapping is right for exact product colours (C93), film-like mapping for sunlit scenes (C94). The studies found do not say which one people take for a photograph.

## Gaps
Body:
- Macaque hand length; degrees of passive shoulder, elbow, wrist and forearm rotation. Two studies hold them (passive joint mobility of free-ranging rhesus monkeys, 1989; pronation and supination in several primate genera, 1979) but their full text could not be opened. A data set with limb bones of 134 rhesus needs a login.
- Spine: no opened figure in degrees for flexion, extension, side bending or twist, and none for how far the shoulder blade adds to reach.
- The passive torque that unwinds a twisted body or crossed arms: no monkey value at all. Any spring used is a tuned number.
- Friction of primate skin on real bark, dry or wet, and of fur on anything. Cork and rock are stand-ins.
- Macaque climbing speed; the distance between body and trunk in centimetres; pulse climbing in macaques; how a climber passes a side branch, goes round a trunk or chooses between trunk and branch.
- Crouch-walk height and speed of a macaque; stalking or hiding posture. The height fractions in C48 are from lemurs on slopes.
- A measured slide down bark.
- How biomechanics models stop limbs passing through each other; only general capsule practice was found.
Rendering:
- No current laptop timings except XeGTAO on one integrated chip. Most costs are from consoles of 2013 or cards of 2016 to 2018.
- No timing of any of these passes on a dense forest with solid leaves, where edges and depth breaks are worst.
- No published 1080p cost found for screen-space reflections, soft shadows, exposure, bloom, clear coat or leaf transmission.
- No official Direct3D 11 version of FSR 2 or the AMD reflections; a community port of the first exists but was not assessed.
- No study of realism with vegetation. The study in C89 used simple blocks.
GPUI:
- The current source could not be opened at its home; the caching rule is from a published fork, and may differ from today's version. No memory figures.

## Conclusion
**Body, what to build.**
1. Bones at 7 kg: upper arm 14.5 cm, forearm 14 cm, thigh 14.5 cm, shank 16 cm, foot 6.5 cm, toes 4 cm. Arms and legs are near equal. Hand length stays a labelled guess until measured.
2. Hip stops: out 35 degrees, in 55, twist 50 each way, and never fully straight. Beyond a comfortable arm (elbow about 130 degrees, upper arm about 120) the trunk has to lean, bend or twist to gain reach, rather than the arm stretching.
3. Grip is force, not a switch: hold = coefficient x inward force, about 0.7 on dry rough surfaces, falling a little as the squeeze grows, much lower only where water covers a smooth surface. Leaning is not holding.
4. On a steep trunk: hips close, elbows near 90 degrees, legs push, arms pull, hands reach round, limbs of one side tend to move together, short quick steps. The limb order is from bonobos and the elbow angle and heights from lemurs, not macaques. Coming down is lower (two thirds to three quarters of level height), slower by a fifth to nearly a half, and backward or sideways.
5. A low walk is a compliant walk: bent elbows that give, long contact (60 percent or more), feet barely lifted. A height of 70 to 75 percent of standing is an inference from lemurs, not a macaque measurement.

**Rendering, in order of gain per millisecond (the order is a judgement; the costs are cited above).**
1. Physically based sky with aerial perspective, driving both sun and ambient colour. 2. Occlusion with a bit mask, multi-bounce and bent normals, then its one-bounce colour at half resolution. 3. Leaf transmission, with roughness widened by normal variance and a thin coat when wet. 4. Shadows whose softness grows with distance, plus contact shadows. 5. Histogram exposure, a film-like curve with a smooth path to white, faint threshold-free bloom. 6. Temporal antialiasing with true motion vectors for every moving leaf. 7. Two-pass occlusion culling with indirect draws, which buys the time for the rest. 8. Froxel light shafts. 9. Clouds and reflections last.
Leave out: visibility buffer, mesh shaders, Nanite-like clusters for leaves.
The one controlled realism study found points the same way: soft shadows and rough surfaces before more objects.

**GPUI ideas worth taking.** Redraw an interface panel only when marked dirty and replay the rest; a handful of instanced primitives sorted by kind; boxes and shadows by formula; one glyph atlas; a per-frame arena; opaque first with depth; animate by transform.

## What changed
Built on 2026-12-21 and 22: friction on bark, a head that stays out of wood, limbs that keep apart, a chest that carries the shoulders, crossed arms that wind back, crouching as a switch
(`player.cpp`, `body.cpp`), and the Photographic level (`photo.inl`, `photo.hlsl`). Crouch pace and the torque of crossed arms had no source and are `tuned`.
