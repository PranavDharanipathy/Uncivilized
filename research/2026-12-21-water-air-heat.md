# Air, temperature, water, soil and tall grass: formulas for a real-time world

## Question
Which formulas and constants, cheap enough for a 240 Hz body and an 8 km map on one ordinary PC, describe air, temperature, water and soil, and where and why does tall grass grow in nature?

## What it decides
- Drag, wind, gusts, thermals and slope winds on a falling or swinging body.
- The day and season curve of air and ground temperature per biome, and when dew, frost and wet fur matter.
- Wave size on lakes, splashes, streams, water colour, and which water method goes where.
- What a cut bank, a hole and a dry or wet surface are made of.
- Where tall grass stands, how tall and dense it is, and how its edges look.

## Method
Web searches in plain subject terms, then the pages and papers were opened. Web pages were read through a fetch tool that answers questions about the page, so a figure can be missed or misread; key tables should be checked again before a value becomes a test. PDFs were read as extracted text, mostly the sections with the formula or table, so many grade A papers are marked partial. Grade C means a search summary only. Rows that start with "Derived" are my own arithmetic from the cited formula, not a published figure. The claims do not repeat `2026-12-21-grass-soil-rain.md`, which already covers grass species, soil types by biome, cracks as patterns, raindrops and infiltration.

## Claims

### Air

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C1 | Humid air density: rho = pd/(287.058 T) + pv/(461.495 T), pv = RH x psat, psat = 0.61078 exp(17.27 Tc/(Tc+237.3)) kPa. Dry at sea level: 1.2923 (0 C), 1.2466 (10), 1.2041 (20), 1.1644 (30), 1.1455 (35) kg/m3 | density-air-wiki | medium |
| C2 | Pressure with height in the troposphere: p = 101325 (1 - 0.0065 h/288.15)^(g x 0.0289652/(8.314 x 0.0065)) Pa | density-air-wiki | medium |
| C3 | Air viscosity (Sutherland): mu = 1.716e-5 (T/273)^1.5 (273+111)/(T+111) Pa s; a power law 2.791e-7 T^0.7355 covers -20 to 400 C | comsol-sutherland, viscosity-wiki | high |
| C4 | Derived from the Sutherland form: 17.2 (0 C), 17.7 (10), 18.1 (20), 18.6 (30), 19.1 (40) uPa s | comsol-sutherland | medium |
| C5 | Sphere drag for Re < 1e6: Cd = 24/Re + 2.6(Re/5)/(1+(Re/5)^1.52) + 0.411(Re/2.63e5)^-7.94/(1+(Re/2.63e5)^-8) + 0.25(Re/1e6)/(1+Re/1e6) | me405-sphere-drag, morrison-2013 | high |
| C6 | Cheap segmented sphere drag: 24/Re below 0.1; 24/Re(1+0.0916Re) to 5; 24/Re(1+0.158Re^(2/3)) to 1000; 0.4+24/Re+6/(1+sqrt Re) to 2e5 | me405-sphere-drag | medium |
| C7 | A smooth sphere drops from Cd about 0.5 to 0.2 near Re 3e5; roughness moves the drop to lower Re, and a rough sphere keeps about 0.47 at Re 1e6 | drag-crisis-wiki, drag-coefficient-wiki | high |
| C8 | An upright person has Cd 1.0 to 1.3 and a skier 1.0 to 1.1: a limbed body does not behave like a smooth ball | drag-coefficient-wiki | medium |
| C9 | Terminal speed Vt = sqrt(2mg/(rho Cd A)) and from rest v = Vt tanh(g t/Vt); a skydiver reaches 55 m/s, half of it in 3 s and 90 percent in 8 s | terminal-velocity-wiki | medium |
| C10 | A falling cat reaches about 27 m/s | high-rise-syndrome-wiki | low |
| C11 | Derived for 7 kg at 20 C: Vt = 43.6, 33.8 and 27.6 m/s for Cd A = 0.06, 0.10 and 0.15 m2. The Cd A values are assumed, not measured | terminal-velocity-wiki | low |
| C12 | Mean wind: u(z) = (u*/0.41)[ln((z-d)/z0) + psi], d = 2/3 to 3/4 of plant height; z0 0.001-0.005 m snow or desert, 0.01-0.05 grass, 0.1-0.25 crops, 0.5-1.0 brush and forest | log-wind-wiki, roughness-length-wiki | high |
| C13 | Roughness length: open water 0.0002 m, mud or snow 0.005, open grass 0.03, bushes 0.5, forest 1.0; about a tenth of element height | roughness-length-wiki | medium |
| C14 | Inside a canopy, for z from 0.5 h to h: u(z) = u(h) exp[a(z/h - 1)], u(h) about 3.13 u*, d about 0.65 h, z0 about 0.1 h; a = 2.5-2.8 oats and wheat, 2.0-2.7 corn, 1.3 sunflower, 1.0-1.1 small evergreens, 0.4 orchard | stull-canopy | medium |
| C15 | Spruce attenuation a = 2.4 | biomet-lecture-20 | low |
| C16 | Gust spectrum (Kaimal): n S(n)/u*^2 = 105 f/(1+33 f)^(5/3), f = n z/U; it falls as 0.26 f^(-2/3) at high frequency | simiu-2019 | high |
| C17 | Gust variance over u*^2: 6.25 over water, 6.0 open ground, 5.25 suburban, 4.85 woodland or town | simiu-2019 | high |
| C18 | Derived turbulence intensity (k 0.4, no displacement): about 0.98/ln(z/z0) open and 0.88/ln(z/z0) woodland; 0.17 at 10 m over grass with z0 0.03 | simiu-2019 | medium |
| C19 | Gust length along the wind at 10 m: 190 m (z0 0.0002), 110 m (0.03), 64 m (0.25), 45 m (1.0) in the design standard quoted; near the ground it grows in proportion to height | simiu-2019 | high |
| C20 | Dryden gusts below 1000 ft (h in ft): Lw = h, Lu = Lv = h/(0.177+0.000823h)^1.2; sigma_w = 0.1 W20, sigma_u = sigma_w/(0.177+0.000823h)^0.4; W20 = 15, 30, 45 knots for light, moderate, severe | dryden-mathworks | medium |
| C21 | By day over a forest, convective cells 20 to 50 canopy heights across pass over; they are at least 10 times larger than the canopy-top eddies | shaw-2013 | high |
| C22 | Canopy-top gusts arrive about 8 shear lengths apart (shear length = u/(du/dz) at the top) | raupach-1996 | low |
| C23 | Thermal strength: w* = (Qov zi g/T)^(1/3); mean updraught w = w*(z/zi)^(1/3)(1 - 1.1 z/zi), greatest at 0.25 zi at about 0.45 w*; zero at sunrise and sunset | allen-2006 | high |
| C24 | Thermal radius r2 = max(10, 0.102 (z/zi)^(1/3)(1 - 0.25 z/zi) zi) m; desert monthly mean w* 1.14 (January) to 2.69 m/s (July), mean zi 441 to 1975 m | allen-2006 | high |
| C25 | Night downslope wind: on 21-41 degree slopes a jet 0.2-2 m above ground at 1-4 m/s; on 1-9 degree slopes 4-50 m up at 2-6 m/s, flow 100-150 m deep; it sets up within two hours of sunset | farina-zardi-2023 | high |
| C26 | Day upslope wind: up to a few hundred metres deep, often 3-5 m/s, strongest some tens of metres up | ams-anabatic | low |
| C27 | Lake breeze: about 5 m/s (to 6), several hundred metres deep, reaching less than half the lake width inland, seen on lakes as small as 2 km | lake-breeze-utah | medium |
| C28 | Sea breeze: 1-2 km deep, 10-100 km inland, stopped by offshore wind over 8 knots; the night land breeze is weaker | sea-breeze-wiki | medium |
| C29 | Eddies behind a trunk or boulder shed at f = St U/D with St = 0.198(1 - 19.7/Re) for Re 250 to 2e5; shedding starts near Re 47 | karman-street-wiki | medium |
| C30 | Behind one 6.5 m oak the wind fell to 27 percent of upstream in late October and about 10 percent in full leaf, lowest at 0.6 of tree height, with a shear layer 1-2 m wide | angelou-2022 | high |

### Temperature

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C31 | Day curve: T = Tn + (Tx-Tn) sin[pi(h - hr - c)/(hs - hr + 2a - 2c)], h, hr, hs in hours; night is exponential decay with b; site means a 2.79 h, b 3.16, c 0.79 h | pmc5874280 | high |
| C32 | Fitted daily constants (a, b, c): air at 1.5 m 1.86, 2.20, -0.17; air at 10 cm 1.52, 2.00, -0.18; soil surface 0.50, 1.81, 0.49; soil 10 cm down 0.45, 2.28, 1.83 | trenchr-sineexp | medium |
| C33 | Air is warmest about 3-5 pm and coolest near dawn; daily range is 5.6 C or less in the humid tropics and 22-28 C in high deserts; the hot skin of summer air is 1-3 cm thick | diurnal-air-wiki | medium |
| C34 | Lapse rate: 9.8 C/km dry, 3.6-9.2 moist, 6.5 standard | lapse-rate-wiki | medium |
| C35 | Ground slab (force-restore): dTg/dt = C1 G - C2(Tg - T2), G = Rg + eps(L - sigma Tg^4) - H - LE; C1 = 2/(c d), C2 = 2 pi/86400 per s, d = sqrt(2 lambda/(c omega)); close to a 100-layer model | pleim-gilliam-2009 | high |
| C36 | Soil heat capacity c = (1 - wsat) 1.13e6 + w 4.18e6 J/m3K; vegetated ground uses C1 = 8e-6 K m2/J | pleim-gilliam-2009 | high |
| C37 | The daily wave has a damping depth of 0.14-0.16 m in silty clay and is gone by 60 cm; the surface swing was 9.6-15.5 K | ren-xue-2004 | high |
| C38 | Heat capacity (MJ/m3K) / conductivity (W/mK): wet sand 2.08/1.68, dry sand 1.12/0.17, wet marsh soil 3.06/0.84, peat 0.54/0.06, old snow 1.05/0.29, new snow 0.21/0.08, water 4.18/0.63 | huckley-thermal | medium |
| C39 | Derived daily damping depth: wet sand 0.15 m, new snow 0.10, old snow 0.09, wet marsh soil 0.09, dry sand 0.06, peat 0.055 | huckley-thermal | medium |
| C40 | Bowen ratio (sensible over latent heat): desert over 10, semi-arid 2-6, temperate forest and grass 0.4-0.8, rainforest 0.1-0.3, warm ocean under 0.1 | bowen-ratio-wiki | medium |
| C41 | Emissivity: water 0.96, snow 0.8-0.9, ice 0.97-0.99, plants 0.92-0.96, land 0.65-0.99 | emissivity-wiki | medium |
| C42 | Albedo: conifer forest 0.08-0.15, deciduous 0.15-0.18, bare soil 0.17, green grass 0.25, desert sand 0.40 | albedo-wiki | medium |
| C43 | Extreme desert afternoon (air 49 C), maxima in sun / shade: porous rock 77/41, sand 62/40, concrete 62/41 C; sun adds 20-31 C | jbcr-surfaces | high |
| C44 | Dry desert soil at 0.4 cm reached 71.5 C with air at 42.5 C; on a 12 C late-winter day sunny ground was 13-19 C and shaded 4-8 C | nasa-hottest | medium |
| C45 | Under tropical forest it is 1.6 C cooler on average, the daily range is 1.7 C smaller, and nights are 0.37-0.87 C warmer | pmc10805846 | high |
| C46 | By leaf area index (LAI, Borneo): max air 36.7 - 2.45 LAI, min air 21.9 - 0.08 LAI, max soil at 10 cm 29.5 - 1.28 LAI, min soil 24.7 - 0.37 LAI C, max vapour deficit 2412 - 504 LAI Pa | hardwick-2015 | high |
| C47 | Averaged over the world's forests, the daily maximum is about 4 C lower and the minimum about 1 C higher than outside | cnrs-canopy | medium |
| C48 | Night inversion in mountain valleys: as much as 25 F in 250 vertical feet (14 C in 76 m); the warm belt at its top has the highest minimum and the smallest daily range | forest-encyclopedia-inversion | medium |
| C49 | Valley floor 8.0-8.5 C colder than the heights on inversion nights at Albuquerque | nws-abq-inversion | low |
| C50 | Rain-cooled air spreads at about 10 m/s and lasts 2-3 h | cold-pool-wiki | medium |
| C51 | Median cooling by such an outflow 2.95 K (virtual potential temperature) with a 4.3 m/s gust | cold-pool-dlr | low |
| C52 | Dew point: g = ln(RH/100) + 17.625T/(243.04+T), Td = 243.04 g/(17.625 - g), -40 to 50 C; quick form Td = T - (100-RH)/5 above 50 percent | dew-point-wiki | medium |
| C53 | Dew forms when a surface is below the dew point on clear, calm, humid nights: at most about 0.8 mm a night, rarely over 0.5 | dew-wiki | medium |
| C54 | Frost forms when the surface is below the frost point, first in hollows where cold air drains; thick white frost needs over 90 percent humidity and under -8 C | frost-wiki | medium |
| C55 | Open-water evaporation (mm/day): E = [m Rn + 6.43 g (1 + 0.536 U)(es - e)]/[L(m + g)], Rn MJ/m2 day, U m/s at 2 m, pressures kPa, g = 0.0016286 P/L kPa/K, L MJ/kg | penman-wiki | medium |
| C56 | Wind chill: 13.12 + 0.6215T - 11.37 v^0.16 + 0.3965 T v^0.16 (v km/h at 10 m, T to 10 C, v over 4.8). Warm-weather form: T + 0.33e - 0.70v - 4.00 (e hPa, v m/s). Both are for people | wind-chill-wiki | medium |
| C57 | Macaque body temperature is 37-39.5 C and the core swings 1.0-1.25 C between day and night | pmc8628529, pmc3107936 | high |
| C58 | At 25 C macaque tissue conductance is 8.9-11.9 W/m2K and metabolic heat 42.5-47.6 W/m2 of skin (crab-eating to Japanese) | jjp-macaque | medium |
| C59 | Rhesus are thermoneutral at 24.7-30.6 C; above it they sweat, starting near a core of 38.0 C, and do not pant; at 40 C sweat loss is about 4 times resting water loss | rhesus-sweating-search | low |
| C60 | Coyote fur conducts about 0.046 W/mK at -10 C | coyote-fur | low |
| C61 | Lightly wet reindeer fur loses no more heat than dry; heavy rain raises the loss strongly | reindeer-wet-fur | low |
| C62 | Rats and rabbits cool in water at 30 C or below in proportion to the temperature gap; large dogs do not cool at 20 C or above | immersion-1946 | low |
| C63 | Lowland rainforest (Manaus): mean 27.4 C (26.6-28.6 by month), daily range 7.5-9.6 C, humidity 75-86 percent, rain 2362 mm | manaus-wiki | medium |
| C64 | Savanna woodland (Lusaka): mean 21.4 C (15.9 July, 24.3 November), daily range 9-10 C wet and 16-17 dry season, humidity 46-82 percent, rain 729 mm | lusaka-wiki | medium |
| C65 | Monsoon forest (Chiang Mai): mean 26.2 C (22.0 January, 29.5 April), daily range 7.6 C (August) to 16 (February), humidity 54-82 percent, rain 1139 mm | chiang-mai-wiki | medium |
| C66 | Cloud forest (Monteverde, about 1400 m): mean 18 C, humidity 74-97 percent, rain about 3000 mm | monteverde-wiki | medium |
| C67 | Temperate forest (Asheville): mean 14.1 C (3.7 January, 23.9 July), daily range 11-14 C, humidity 66-84 percent, rain 1260 mm | asheville-wiki | medium |
| C68 | Taiga (Fairbanks): mean -2.1 C (-22.4 January, 17.2 July), daily range 9.5-13 C, humidity 50-74 percent, 296 mm | fairbanks-wiki | medium |

### Water

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C69 | Water density (kg/m3): 999.84 (0 C), 999.97 (4), 999.70 (10), 998.21 (20), 995.65 (30); ice 916.7 | water-data-wiki, water-properties-wiki | high |
| C70 | Water viscosity (mPa s): 1.792 (0 C), 1.308 (10), 1.005 (20), 0.801 (30) | water-data-wiki | medium |
| C71 | Derived viscosity at 4 C: 1.56 mPa s, from mu = 0.02939 exp(507.88/(T - 149.3)), T in K | viscosity-wiki | medium |
| C72 | Surface tension (mN/m): 75.64 (0 C), 74.22 (10), 72.75 (20), 71.18 (30) | water-data-wiki, surface-tension-wiki | high |
| C73 | A sphere moving in water carries added mass equal to half the water it displaces | added-mass-wiki | medium |
| C74 | A towed mink carcass had drag 1.24 v^1.82 N (v m/s): the only surface-swimming mammal drag found | williams-1983-mink | low |
| C75 | Waves: omega^2 = (g k + sigma k^3/rho) tanh(k h). Deep (h over half a wavelength): c = sqrt(g/k), energy travels at c/2. Shallow (h under 1/20): c = sqrt(g h) | dispersion-water-wiki | medium |
| C76 | The slowest ripple travels at 0.23 m/s with a wavelength of 1.7 cm; anything slower makes no steady wave | capillary-wave-wiki | medium |
| C77 | Lake wave height: Hs = (U^2/g) 0.283 tanh(0.0125 (gF/U^2)^0.42), deep water | smb-height | medium |
| C78 | Lake wave period: Ts = 7.54 (U/g) tanh(0.077 (gF/U^2)^0.25) | smb-period | low |
| C79 | Derived from the two formulas above (Hs, Ts): wind 5 m/s over 200 m 0.06 m, 0.9 s; over 1 km 0.11 m, 1.3 s; wind 10 m/s over 1 km 0.25 m, 1.8 s; over 3 km 0.39 m, 2.4 s | smb-height, smb-period | low |
| C80 | JONSWAP: S(f) = alpha g^2 (2 pi)^-4 f^-5 exp(-1.25 (fp/f)^4) 3.3^exp(-(f-fp)^2/(2 s^2 fp^2)); fp = 3.5 (g/U)(gF/U^2)^-0.33 Hz; alpha = 0.076 (gF/U^2)^-0.22; s = 0.07 below fp, 0.09 above | jonswap-course-code | medium |
| C81 | Breaking: H/L at most 0.142 tanh(kh), so 1/7 in deep water; in shallows at H/h about 0.78-0.88; spilling 0.6-0.8, plunging 0.8-1.2; white caps are rare below steepness 0.05 | wave-breaking-libretexts | medium |
| C82 | Shoaling and narrowing: H b^(1/2) h^(1/4) stays constant while the wavelength is over 20 depths | greens-law-wiki | medium |
| C83 | A steady swimmer's wake fills 19.47 degrees either side, with wavelets at about 53 degrees; it narrows at high speed for its length | kelvin-wake-wiki | medium |
| C84 | A cavity behind a small fast diving sphere pinches off after about (1/4) sqrt(U^2/(g R)) R/U, about half way between surface and sphere | aristoff-bush-2009 | high |
| C85 | A central jet can rise without any air cavity: H/D scales as [r/(r+Cm)] Fr^1.125 We^-0.375 Re^0.5, r = density ratio, Cm about 0.5, tested for 15-40 mm spheres | worthington-2024 | high |
| C86 | Stream speed V = (1/n) R^(2/3) S^(1/2); n 0.025-0.033 clean straight, 0.075-0.150 weedy, short grass on a floodplain 0.020-0.035, brush and trees 0.035-0.160, dense willow 0.110-0.200 | manning-wiki, txdot-manning | high |
| C87 | Hydraulic jump: h2/h1 = (sqrt(1+8Fr^2)-1)/2, energy loss (h2-h1)^3/(4 h1 h2); waves only at Fr 1-1.7, weak to 2.5, unsteady to 4.5, steady and foaming to 9; length about 4-6 times h2 | hydraulic-jump-wiki | medium |
| C88 | Clear water absorption (per m): 450 nm 0.0092, 500 0.0204, 550 0.0565, 600 0.222, 650 0.340, 700 0.624 | pope-fry-1997 | high |
| C89 | Reflection: R = 0.02 + 0.98(1 - cos)^5 for n = 1.333 | schlick-wiki, water-optics-wiki | high |
| C90 | Open sea clouds light at 0.03-0.1 per m with a body reflectance near 0.04; light gathers in thin moving lines a few metres down, brightness = 1/projected area | tessendorf-2004 | high |
| C91 | Water is densest at 4 C, so a lake turns over when its surface passes 4 C; still water passes heat a metre down in about a month; lakes under about 3 m mix often | lake-stratification-wiki, thermocline-wiki | high |
| C92 | Summer thermocline depth 2.50 A^0.21 m (r 0.84, area unit not verified) | ela-thermocline | low |
| C93 | Thermocline depth depends mainly on area for lakes under 25 km2 | gorham-boyce-1989 | low |
| C94 | A shallow tropical reservoir builds 0.5-3.5 C of layering by day and mostly loses it at night | kranji-stratification | low |
| C95 | Virtual pipes: flow += dt C g dh (outflow only), limited to the water in the cell; depth += dt(in - out)/area; ran 2048 x 1024 with erosion at over 20 frames a second in 2008 | stava-2008 | high |
| C96 | Shallow water equations give fronts, jumps and flooding but one surface height per cell and no dispersion: long waves only | swe-wiki | medium |
| C97 | FFT waves suit deep open water and ignore the bed; 128-512 points a side is enough; they repeat, and foam goes where the folding test is negative | tessendorf-2004, darles-2011 | high |
| C98 | Wave particles handle many wakes cheaply (4.8 frames a second with 1,681 boats on a 2005-era card) but not strong currents | wave-particles | medium |

### Soil

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C99 | Crumbs and clods (mm): granular under 1, 1-2, 2-5, 5-10, over 10; platy the same; blocky under 5, 5-10, 10-20, 20-50, over 50; prisms under 10, 10-20, 20-50, 50-100, over 100 across | usda-structure | high |
| C100 | Roots by depth: share above d cm = 1 - b^d. b and percent in top 30 cm: tundra 0.914/93, boreal 0.943/83, temperate grass 0.943/83, tropical evergreen 0.962/69, temperate deciduous 0.966/65, savanna 0.972/57, temperate conifer 0.976/52 | jackson-1996 | high |
| C101 | At a bank or hole: litter, dark topsoil, sometimes a pale leached layer, then brown or red subsoil | soil-horizon-wiki | medium |
| C102 | Dark means organic matter, red oxidised iron, yellow iron with less air, grey or blue waterlogged, mottles in between; value changes with moisture | soil-color-wiki | medium |
| C103 | Heavy clay dries to prisms outlined by cracks 5-10 mm wide that deepen with drying, at least 1 cm wide at 50 cm down in a true Vertisol; clods of 1-10 cm crumble to mulch; very hard dry, very plastic wet | fao-tropical-clays | medium |
| C104 | Clay hummocks (gilgai) have a wavelength of 2-8 m and a height of 15-50 cm | fao-vertisols | high |
| C105 | Rain crust: a skin of tenths of an inch over a washed-in layer to about 1 inch; it passes water 100-1000 times worse than the soil below | psu-soil-crusting | medium |
| C106 | Roots almost stop at about 2 MPa penetration resistance | psu-penetrometer | low |
| C107 | Worm casts last 2-11 months | worm-casts-half-life | low |
| C108 | About 17.9 worm casts per m2 in tropical pasture against 0.2 in native savanna | worm-casts-colombia | low |
| C109 | Firm clay yields at about 50 kPa and resistance grows almost linearly with depth; a soft layer over a firm one records the widest range of tracks | falkingham-2014 | high |
| C110 | A walking human foot presses 60-80 kPa | ground-pressure-wiki | low |

### Tall grass

| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C111 | Dambos are treeless grassy hollows 50 m to 1 km wide in central Zambia, 500-5000 m in Luapula; trees stop at the margin, scattered trees stand on the flank, none in the centre | fao-dambo, dambo-wiki | high |
| C112 | Water keeps trees out of a dambo: the water table is within 20 cm of the surface or above it in the rains, within 50-100 cm most of the year, 0.8-1 m at the driest | fao-dambo | medium |
| C113 | Dambo grasses: Echinochloa pyramidalis, Setaria and Hemarthria where the soil is rich; Hyparrhenia bracteata, Trachypogon, Andropogon and sedges where it is poor | fao-dambo | medium |
| C114 | Dambo clay is grey or black against red uplands | dambo-wiki | medium |
| C115 | Terai tall grass is renewed by yearly monsoon-flood silt; Saccharum spontaneum takes fresh silt first, S. bengalense the next terrace up | terai-duar-wiki | medium |
| C116 | Saccharum spontaneum reaches 3 m | saccharum-spontaneum-wiki | medium |
| C117 | Terai grass makes 1.2 (Imperata), 1.6 (Narenga) and 1.65 (S. spontaneum) kg/m2 a year; river action sets the pattern | lehmkuhl-chitwan | low |
| C118 | Elephant grass is 4-7 m tall in clumps to 1 m across, by water and forest edges, not in full shade | elephant-grass-feedipedia | medium |
| C119 | Hyparrhenia rufa is 0.6-2.4 m tall on black clay, seasonally flooded ground and open woodland, and regrows after fire | hyparrhenia-feedipedia | medium |
| C120 | Grazing lawns in western Tanzania were 47 cm tall against 60 cm outside, in patches of about 70 x 70 m; dry biomass 214 against 278 g/m2 was not a significant difference | issa-lawns | high |
| C121 | Grass on termite mounds stood 55 cm against 39 cm, with an influence out to about 30 m; dry biomass 238 against 172 g/m2 was not a significant difference | issa-lawns | high |
| C122 | Mopane savanna grass thins in a line with tree cover: 1864 - 26.8 x cover percent kg/ha in a wet year, 1326 - 17.3 x cover in a dry one; the grass response to fertiliser stops within about 0.2 m of the patch edge | mopane-grass | high |
| C123 | In Kruger trees raise the grass under them at 496-550 mm of rain a year but not at 737 mm | kruger-trees-grass | high |
| C124 | Wildebeest use grass under 5 cm most; late burns were grazed so that 91 percent stayed under 10 cm, early burns 28 percent | kruger-fire-lawns | low |
| C125 | Drakensberg montane grassland is about 0.5 m tall and looks closed, yet tuft bases cover only 15-21 percent of the ground | everson-how-2021 | high |
| C126 | Sedge meadow: 4.5-5.6 tussocks per m2, about 15 cm tall | sedge-tussocks | low |
| C127 | Floodplain meadow, first cut: 271-340 g/m2 low and moist against 141-180 higher and dry, for 0.8 m of height difference | floodplain-biomass | high |
| C128 | Floodplain meadows yield 5-6 t of hay a hectare, up to 8, fed by flood silt | ou-floodplain, pladias-foxtail | high |
| C129 | Subalpine meadow: 377 g/m2 on wet flats against 98 g/m2 (38 percent cover) on dry benches | sierra-meadows | high |
| C130 | Without snow, fire or grazing trees take a mountain meadow: 8 percent tree cover in 1950, 35 percent in 2007 | meadow-invasion | low |
| C131 | A treefall gap closes when regrowth passes about 2 m, at up to 5-7 m a year; lianas can hold one low for 13 years | treefall-gap-wiki | medium |
| C132 | New treefall gaps average 312 m2 in a Papua New Guinea mountain forest | png-gaps | low |

## Disagreements
- **Sutherland constant for air:** 111 K in one manual (comsol-sutherland) and 113 K on Wikipedia (viscosity-temp-wiki). The difference is far below anything a player could notice.
- **JONSWAP peak frequency:** CodeCogs (jonswap-codecogs) gives 2.84 g^0.7 F^-0.3 U^-0.4 and labels it rad/s. That makes a 5 m/s wind on 1 km of water raise 6.8 s waves. Read as hertz it gives 1.08 s, which agrees with the course code (1.05 s) and with SMB (1.3 s). The label is almost certainly wrong; the claims use the course-code form.
- **Gust length:** at 10 m over open ground the design standard gives 110 m, the authors' own formula 91 m, and another equation in the same paper 41 m. Treat it as uncertain by a factor of 2 to 3.
- **Kaimal area:** integrating the Kaimal curve gives a variance of 4.77 u*^2, less than the 6.0 the same paper lists for open ground.
- **Dryden scales:** a later handbook (seen in a search summary only) defines the vertical and side scales with a factor of 2 that the MathWorks page does not use.
- **Pure water absorption in blue:** the older table on Wikipedia has 0.0285 per m at 450 nm; Pope and Fry measured 0.0092. Pope and Fry is the primary measurement. In red they agree. Real lakes are far less clear than either.
- **Blocky soil sizes:** the USDA table has fine blocks at 5-10 mm; another classification seen in a search summary has them under 10 mm.
- **Gilgai height:** one FAO chapter prints 1-10 m, another 15-50 cm. The first is probably a misprint.
- **Share of Zambia that is dambo:** 10-12 percent on Wikipedia, 4.6 percent in the FAO text.
- **When a gap counts as closed:** regrowth of 2 m for some authors, 10-20 m for others.
- **Cooling by a canopy:** 1.6 C on average in one tropical review, about 4 C at the daily maximum in a worldwide one. They measure different things (mean against maximum).

## Gaps
- **Tumbling furry body:** no drag coefficient or frontal area for a monkey or any furred mammal in free fall. Sphere data do not carry over directly, and the terminal speeds here rest on assumed Cd A.
- **Wind:** no value of the attenuation constant for tropical forest, none below half canopy height, and none for tall wild grass. No measured length of the lee bubble behind a boulder.
- **Ground temperature:** no measured midday figures for living grass, wet soil, snow or forest floor in sun and shade side by side. The desert figures are extremes, not savanna.
- **Rain cooling** at a point on the ground: only search summaries.
- **Monkey heat balance:** no fur conductivity or thickness for a macaque, no wet-fur factor, no cooling rate in water, and no opened source on sweating. The heat stress behaviours were not found with thresholds.
- **Cloud forest:** no monthly temperatures or daily range.
- **Lakes:** epilimnion temperature, thermocline gradient, warming or cooling rate per day, and wave damping rate were not found. The thermocline formula has an unverified area unit.
- **Splash:** crown height, ring speeds and the jet prefactor were not found, nor anything for a body the size and shape of a monkey.
- **Swimming:** no macaque or dog drag, speed or posture.
- **Streams:** nothing opened on eddies behind rocks or on how much foam a jump makes.
- **Lake optics:** no scattering values for lakes or rivers, and no measured size for caustic lines.
- **Refraction in shallows:** no separate source; it follows from the dispersion relation.
- **Soil:** no Munsell values by biome, no wet and dry colour pairs, no slip or friction numbers for wet soil, no worm cast sizes from an opened page, no stone content by biome, and no monkey foot pressure or track depth.
- **Tall grass:** shoots per square metre were not found for any of the places. No heights for floodplain meadow, no grass density in forest gaps, and no measured edge width except the 0.2 m one, which comes from fertilised plots and not from a natural edge.
- **Not measured on a machine:** the frame rates quoted for water methods are from 2005-2008 hardware. Nothing here was timed on the target PC.

## Conclusion
- **Body in air:** use density and Sutherland viscosity from the local temperature, and a bluff-body drag coefficient near 1 instead of the sphere curve for a spread body. Use the sphere curve for fruit, stones and drops.
- **Wind:** a log profile above plants, an exponential one inside, gusts from the Kaimal or Dryden shape, and slow large cells by day. Slope and lake winds are 1-6 m/s and follow the sun.
- **Temperature:** one sine-exponential curve per biome for air, plus one force-restore equation per ground type, is enough. Shade, wetness and leaf cover change the inputs, not the method.
- **Water:** on a small lake the waves are 5-40 cm high with periods of 1-2.5 s. FFT waves suit open water, shallow-water or virtual-pipe cells suit streams and shores, and local wave particles or ripples suit wakes and splashes. No single method does all three.
- **Soil:** crumb, clod, crack, crust and root sizes are known well enough to model in relief. Colours and grip are not.
- **Tall grass:** it stands where something keeps trees out: a water table near the surface, yearly flood silt, fire, grazing or snow. Density follows moisture over height differences of less than a metre.

## What changed
Built on 2026-12-21 and 22 (`heat.cpp`, `water.cpp`, `splash.cpp`, `climate.cpp`, `waves.cpp`): temperatures of air, ground and water; breezes, slope winds, thermals and eddies; 112 waves that
stand by wind and open water; streams by Manning's formula; lift, drag and carried water on a body. Twelve lab tests, 31 ledger entries. The spread of the sun's glitter, the amount of whitecaps and how
thick mist looks had no source and are chosen by eye.
