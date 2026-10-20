# Asset sources

## User-supplied HowToFish character, weapon and attachment files (2026-10-18)

- Source: the three Blender files supplied from the user's Desktop. Byte-identical copies are retained under SourceArt/Actors/Originals; inventory.json records the SHA-256 fingerprints. Their embedded README text identifies meshes/textures extracted from How to Fish, a Unity Steam game. That text is recorded as provenance, not treated as workflow instructions or a redistribution license.
- All embedded Python execution was disabled when opening the files. Original source files are unchanged. The adaptation preserves 17 humanoid rigs, exports five firearm bodies and 30 optional attachments, and retains the 32×32 palette image. New simple in-place idle/walk/run/hold clips and material tints were authored for this project; they are not original game animations. The source had no animation actions.
- Native runtime assets are under Content/Actors. Full hand/finger animation, weapon mechanism animation, knives/bows/fishing tools and physical ragdolls are outside this update. No public redistribution or commercial rights for the supplied original meshes/textures were established by this import. No assets were purchased.

## Full user-supplied fleet and city expansion (2026-10-18)

- The same user archive now supplies all 80 catalog vehicles. Each original GLB, its SHA-256 and adaptation manifest are retained under SourceArt/Vehicles/<vehicle>. No archive scripts were executed. The personal-research/rendering restriction quoted below continues to apply to the entire fleet; no commercial redistribution license was established.
- Removed 538 controlArm parts. Preserved separate six-wheel geometry. The incomplete BMW_2002Turbo_73 was repaired with duplicated front wheels at an approximate rear axle position. Original files are unchanged.
- Runtime fleet: Content/Vehicles/Fleet; shared native materials: Content/Vehicles/Common. No original texture images were present.
- The expanded road network, sports grounds, airport, service stop, expressway, traffic paths and tall-building layout are original NightBlock work using the already attributed street kit below. They do not copy Gangstar Vegas or GTA models, maps or code.
- Reviewed https://github.com/mkturkcan/valdrada and the official free City Sample Buildings listing https://www.fab.com/listings/008fe959-5511-428e-93bd-f99b1179f6d5. The project continues using the pinned Valdrada modules below; the Fab pack was not downloaded or imported. No purchase was made.

## Historical first RS6 vehicle trial (local prototype)

- User archive: `C:\Users\z1880\Downloads\FH6_Rip_full.zip`; selected entry: `FH6_Rip/glb/AUD_RS6_03.glb`.
- Original selected GLB SHA-256: `39f51aad76bf5f2471780529ec24f7b7a6ceb27b54d9e55196af9fa623402dbe`.
- The supplied README describes extraction from a commercial game and says “产物仅供本地个人研究/渲染使用。” No redistribution or commercial-use license has been verified. This source is separate from the MIT/CC0 street assets below.
- Retained source README: `SourceArt/Vehicles/SOURCE_README.md`; original selected GLB: `SourceArt/Vehicles/AUD_RS6_03/original.glb`.
- Adaptations: body/four-wheel grouping, exact-property material deduplication, axis conversion, wheel pivots, native Unreal materials, driver camera and directional headlights. No bundled archive scripts were executed. No source textures were available in the GLB.
- Runtime assets: `Content/Vehicles/AUD_RS6_03`; the 79 other catalog vehicles have not been imported into the game.

## Valdrada building and street furniture generators

- Author: Mehmet Kerem Turkcan.
- Repository: https://github.com/mkturkcan/valdrada
- Pinned revision: `2724c7938f20e068748ad1fd66e907d2bc662e3e`.
- Source code license: MIT; full copyright and permission notice retained in `ThirdParty/Valdrada/LICENSE`.
- Upstream component-specific license information: `ThirdParty/Valdrada/LICENSING.md`.
- Used: standalone `tenement`, `loft`, `mixeduse` geometry generators, shared geometry/batching/component kit, RNG and procedural sign/awning textures.
- NightBlock adaptations: eight fixed building variants, static GLB export, Unreal PBR material conversion, simplified opacity/weathering treatment and an original street layout around the existing billiards room.
- This integration does not include Valdrada's compiled NYC tiles, OpenStreetMap-derived city data, pedestrians, vehicle banks or private content. It does not run Valdrada's simulation application.
- Generated model source files: `SourceArt/Street/Buildings/`; importable Unreal assets: `Content/Street/`.
- Three.js: MIT, license in `ThirdParty/Valdrada/node_modules/three/LICENSE`.
- Canvas authoring dependency: `@napi-rs/canvas` 0.1.80, MIT; npm package license retained beside its package files. Authoring dependency is not needed to play the game.

## Poly Haven scanned PBR surfaces

License for all listed downloaded texture sets: CC0 1.0 Universal.
https://polyhaven.com/license

- Asphalt: https://polyhaven.com/a/asphalt_02
- Sidewalk: https://polyhaven.com/a/concrete_pavement
- Red masonry: https://polyhaven.com/a/red_brick
- Tan masonry: https://polyhaven.com/a/brown_brick_02
- Stone trim: https://polyhaven.com/a/large_sandstone_blocks
- Plaster/concrete: https://polyhaven.com/a/white_stucco
- Roof/metal surfaces: https://polyhaven.com/a/metal_plate_02

Downloaded at 2K with albedo, OpenGL normal and packed AO/roughness/metalness maps.
NightBlock converts normal-map handedness for Unreal and applies per-building tint and vertex weathering.
Acquisition URLs and SHA-256 digests are recorded in `ThirdParty/Valdrada/provenance.json`.

Asset purchases for this integration: 0 CNY.
