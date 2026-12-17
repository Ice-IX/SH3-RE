# Sound (Sound.act, SH3Sound.act)

How Silent Hunter III makes its sound, as reconstructed from two plugins (crew faces and lip sync
are in [lipssync.md](lipssync.md)):

* **Sound.act**: the engine's generic sound layer: DirectSound 8 output with EAX 2.0 reverb,
  readers for wave / Ogg Vorbis / MP3 files, a sound library, per-category volume, and the
  controllers that scene objects carry (`SoundSource`, `Receiver`, two playlists).
  Source: `src/silenthunter_root/silenthunter3/src/Sound/`.
* **SH3Sound.act**: the game's own sound logic on top of it: ambience, music, the player's
  submarine, other ships, aircraft, sonar pings, the hydrophone, speech and the interface sounds.
  Source: `src/silenthunter_root/silenthunter3/src/SH3Sound/`.

Neither lives in sh3.exe; sh3.exe drives them through messages (see "Messages" below). The
reverse-engineering notes are `re/archive/docs/sound.md` and `re/archive/docs/sh3sound.md`. Everything below is
read from the reconstructed code; points marked *(uncertain)* are inferences.

## Units and conventions

* **Volumes are percent** (0..100) almost everywhere. DirectSound gets
  `attenuation = v/100 * 9400 - 10000` hundredths of a dB, i.e. linear in dB from -100 dB (0 %)
  to -6 dB (100 %) (`CSSource::SetVolume`, Sound.cpp).
* **Pitch** is a frequency factor: playback rate = sample rate * pitch, clamped to 100..200000 Hz.
* **Positions**: sound sources and the listener pass the scene's world coordinates **times 10**
  to DirectSound. A sound's `MinRadius`/`MaxRadius` are DirectSound distances (so in the x10
  scale); a 3D sound is stopped when it is farther than `MaxRadius / 10` world units from the
  nearest microphone.
* SH3Sound computes the submarine's **depth as `-10 * world y`** and compares it with metre-like
  thresholds (7, 10, 100, 150, 200) *(the x10 world-to-metre factor is inferred from these)*.
* Engine **rpm** = |shaft angular speed (rad/s)| * 9.549297 (= 60 / 2 pi).
* `dt` is the frame time in seconds. Several controllers treat `dt == 0` (and Sound.act's
  `dt == -1`) as "refresh / finish creation, do not advance".

## Sound.act

### Device and listener (Sound.cpp)

`SoundSystemInit` is reference counted: the first user creates the DirectSound 8 device, sets
the priority cooperative level on the first window of the game thread and creates the primary
buffer as 44.1 kHz, 16-bit stereo. `CSListener` is the 3D listener of the primary buffer; it
gets its EAX `IKsPropertySet` from a small 3D dummy buffer. Listener settings are deferred and
applied by `Commit()` once per microphone update. EAX environments are applied by name
(`SetEnvironment`, through the EAX manager library).

### One sound: `CSSource` (Sound.cpp)

A `CSSource` is one DirectSound buffer filled from a file reader:

* The reader is chosen by extension: `.ogg` -> `COggFile`, `.mp3` -> `CMp3File`, otherwise
  `CWaveFile` (PCM wave only).
* If the decoded file is **at most 16 seconds** long, the whole file is decoded into the buffer
  and the reader is closed. Such a sound is registered as "loaded" and later sounds of the same
  file share its buffer (`DuplicateSoundBuffer`). (The flag for this case is called
  `m_bStreamed` in the source although it means the opposite.)
* Longer files **stream** through a 2-second buffer made of two 1-second halves; `Rewind`
  refills the half that playback has just left, every update (`SoundSourceCtl::Action`).
  MP3 files always stream: their length is unknown until the end and is estimated as at least
  17 seconds.
* Non-looping streams pad the end with silence and stop after the last half.
* Sounds shorter than 150 ms cannot use the equalizer/effects flags.
* All sounds are entered in **`SoundList`**, which implements the global pause: `DisableAll`
  stops every playing (enabled) sound and marks it paused, `EnableAll` resumes them from the
  current position. A sound started while paused is paused at once.

### File readers and the file cache (SoundFile.cpp, Mp3Stream.cpp)

* `CWaveFile`: the DirectX SDK sample wave reader (mmio).
* `COggFile`: vorbisfile on an in-memory copy of the compressed file (callbacks on a memory
  block), decoding 4 KB blocks of 16-bit PCM.
* `CMp3File`: a 32 KB frame reader (`Mp3Stream`) plus mpglib, decoding into a ring of PCM
  buffers (2 as created by `CSSource`, room for 4); samples are converted from float with saturation to 16 bits. Rates come from the
  MPEG rate table (44100 .. 8000 Hz).  (Our build since 2026-12-17: dr_mp3 instead of the mpglib port, 16-bit
  output rounded instead of truncated; a file with no MPEG frame no longer opens; libvorbis 1.3.7 / libogg 1.3.6
  instead of 1.0 for `COggFile`, which ends 37 speech files at ov_pcm_total without 1.0's up to 917 extra silent samples;
  both differences accepted by the user 2026-12-17.  src/tests/Sound/run_mp3_compare.py and run_ogg_compare.py compare them with 1.4b.)
* `MemoryFileCache` (64 entries): whole files kept in memory. Other plugins get it through
  `SoundMgr::GetFileCache`; the Ogg reader looks there first and takes over the data when the
  cache owns it (the music loader uses this, see below).
* A "load progress" callback can be installed with SoundMgr message 0; every file read reports
  its byte count to it *(purpose uncertain)*.

### The sound library and `SoundSource` (SSource.cpp, SSource.h)

The **sound library** is a binary file of records (`SoundDataLib::Serialize`): each record is a
16-bit little-endian length followed by a property record of type `SoundInfo`. SH3 loads
`Data/Sound/SH3.sdl` (SHSound.cpp). The library's folder becomes the base folder for wave names.
A `SoundInfo` holds:

| property | meaning |
|---|---|
| Name | the key controllers look up |
| WaveName | sound file, relative to the library folder |
| Is3D | positioned sound (else plain stereo) |
| Loop, Play | loop; start on the first update |
| Delay | seconds between a start request and the start (0..1000) |
| Volume, VolumeVar | percent; VolumeVar is copied but never applied |
| Pitch, PitchVar | frequency factor; a random +-PitchVar is added at each start |
| DopplerFactor | 0 = no velocity sent to DirectSound |
| MinRadius, MaxRadius | DirectSound distances (defaults 10 / 100) |
| Category | volume category: MUSIC, MENU, AMBIENT, SPEECH, FXMAIN (default), FXSECONDARY, FX3..FX6 = 0..9 |
| Priority | an idle, non-streamed sound without Doppler is only updated every 2^Priority frames |

`SoundSourceCtl` (runtime class **"SoundSource"**) is the controller a scene object carries. On
its first update it copies from the library entry with its own name the fields its mask
(`m_nFlags`, one bit per field) selects, then creates the `CSSource`. Each update:

1. play state: 1 initial (start if `Play`), 2 start requested (restart after `Delay`),
   3 stop requested, 4 resume (continue from the current position), 0 nothing pending;
2. for 3D sounds: find the nearest enabled microphone; if it is a secondary microphone, map the
   position through its transform; stop the sound beyond `MaxRadius / 10` (a looping sound
   restarts when it comes back in range); send position x10 and velocity
   `(position change / previous dt) * 10 * DopplerFactor`;
3. on a start: apply the volume, the pitch (with PitchVar) and the range;
4. refill the streaming buffer; run the message-6 volume ramp.

**Final volume** (percent) = controller volume % * `Volume` % * category level (0..1) * fade
factor / 100. One-shot sounds can be suppressed at certain time-compression values
(`CheckTimeCompression`: Utils' time-compression values 2 and 18; their meaning is not
established).

### Volume categories (SoundMgr.cpp)

`SoundMgr` ("SoundMgr", exported) keeps for each category 0..254 and for the master (255) a
volume in percent (default 100), a fade factor (default 1) and a mute flag. A category's level is

    level = vol[cat] * fade[cat] * vol[255] * fade[255] / 10000   (0 when cat or master is muted)

### Microphones (SMicrophone.cpp)

"Receiver" controllers are the ears. The first one created is the **primary**: it owns the
DirectSound listener, moves it to its target object each frame (position x10, orientation from
the target's world matrix) and commits. Further microphones only keep a transform that maps
positions near them into the primary microphone's frame. Messages: 0 rolloff factor, 500 EAX
environment by name, 1000 enable/disable. The listener's velocity is computed but the setter is
an empty function, so it is never applied.

### Playlists (Playlist.cpp, SdPlaylist.cpp)

* **"SoundPlaylist2"** (`CPlaylist`): plays a list of files one after another, each as its own
  `SoundSource` named like the playlist (so the library entry of that name supplies the sound
  parameters). Properties: `Sounds` list or a `Directory` below `data\sound\` (every .mp3/.ogg/.wav
  in it); `PlayMode` single / sequence / shuffle; `Preload` none / full; `PreloadMode`
  immediately / on a worker thread / a little per update; `WaitMode` force load / wait for the
  song; `DelayMin`..`DelayMax` random pause between tracks (seconds); equalizer flags.
  Status: 1 stopped, 2 playing, 4 pause between tracks, +0x80 waiting for a track to load.
  It answers the SoundSource messages for its current track plus three "previous / next / track n"
  messages.
* **"SoundPlaylist"** (`SdPlaylist`): the simpler older one: all tracks created up front, the next
  one started every `Delay` seconds (sequence or shuffle; `RandomDelay` and `Preload` are not read).

## SH3Sound.act

### Root: "SHSound" (SHSound.cpp)

Created by the game; on its first update it loads the sound library `Data/Sound/SH3.sdl`, applies
the volume options and creates two "Receiver"s: one following the camera, one for the interior.
When a scene starts (`dt == 0`) it creates the hydrophone (`SonarCtl`) on the player's boat, the
music controller (on/off from the option `[SOUND] Music`) and the "blur" sound.

* **Volume options** (game ini, section `[SOUND]`): `VolumeGeneral` = master, `VolumeMusic` =
  category 0, `VolumeFx` = category 4, `VolumeSpeech` = category 3 (percent); saved back on exit.
* **Listeners in the interior**: both listener objects are placed relative to the player's boat
  and its interior model: at the periscope only the heading is kept; with no camera type they
  sit at the boat's origin; otherwise the camera's position in the interior model is mapped into
  the boat. The camera receiver's rolloff factor is 0.7 under water, else 1.
* **Fade-in** after a scene start: every sound's fade factor rises from 0.6 to 1 over 2 s.
* **Blur** (message 0x67): for 5.5 s categories 0..5 are faded to `1 - 0.13 b` and category 9
  (the blur sound itself) to `0.8 + 0.2 b`, with b rising to 1 and back *(presumably the
  concussion effect of nearby explosions)*.

### The ambient environment (SdAmbient.cpp)

The **environment** (`g_nAmbientEnv`) is shared by all controllers:

| value | when |
|---|---|
| 1 | camera outside, above the water (camera y >= 0) |
| 2 | camera outside, below the water |
| 3 | camera type interior or periscope |
| 4 | listening on the hydrophone (overrides the others) |

The camera type comes from the camera's parameter object ("Environment": interior 1,
periscope 2, exterior 3). "AmbientSound" plays one loop per environment (ocean skyline,
underwater, interior, hydrophone, radio room) and cross-fades them over 4 updates with the
table 100/99/97/93/86/30 %. Each change bumps a frame counter that tells the other controllers to
resend their volumes. Wind effects (wind speed 0..15 from the game object):

* the above-water loop is scaled by `0.82 + 0.18 * (wind - 4) / 11` (wind clamped 4..15);
* **gusts** play the wind loop when wind > 5 above water: a random wait of
  `(17 - wind) * 0.5..3.5` s, then a 5-key envelope (2..6 s per key, level 0.8..1),
  volume `(85 + 1.5 * (wind - 5)) * level`, pitch `0.7 + 0.3 * ((wind - 5) * 0.02 + rnd 0..1)`;
* **local rain** plays while it rains and the camera is inside the player unit's bounding sphere;
* on the hydrophone the hydrophone loop is `100 - depth * 0.1` (depth clamped 0..60).

"AmbientVolume" scales listed sounds of an object by situation: volume =
`100 * (ObjectAboveWater | ObjectBelowWater) * (CameraAboveWater | CameraBelowWater |
CameraInterior | CameraSonar)`, the object side chosen by its `ObjectWaterLevel` and the camera
factor by the environment.

### Music (SdMusic.cpp)

Configuration: `data/sound/music/music.cfg`:

* `[GENERAL]` `MinDuration` (default 10 s; at least FadeTime + 4), `FadeTime` (3 s),
  `CertainityTime` (5 s; read but not used by this code);
* `[STATES]` `States=n`, `State<i>=<section name>`; each section has `Id`, `Tracks` and
  `Track<j>` (file names relative to `data/sound/music/`, default `Music.<state>.<j>.wav`).

The game's situation code (a value of the game state) is mapped to a music state each frame
(`GetState`; e.g. one range picks state 3 or 4 depending on whether the player is deep, world
y < -15). A track is a random track of the state; its file is read into memory on a
highest-priority worker thread and handed to Sound.act's file cache before playing (category
MUSIC, exempt from the global pause). Rules:

* 3 s before a track ends, the next random track of the current state is loaded and starts 3 s
  later;
* when the state changes and the current track has played `MinDuration` (when the new state is
  5 or 6: already after 4 s), the new track starts with a cross-fade over `FadeTime`; fade volumes follow
  `100 - 40 t^2` percent;
* on the hydrophone neither music nor gramophone plays.

The **gramophone** is a "SoundPlaylist2" over `data\sound\Gramophone` (sequence, decoded a little
per update) with a separate crackle loop; the game switches between soundtrack and gramophone
and selects previous/next records through SHSound messages.

### The player's submarine: "SubmarineSound" (SdSubCtl.cpp)

* **Engines**: exactly one of diesel (exterior), diesel heard under water, or electric motors
  plays. Pitch is piecewise linear 0.66 / 1.0 / 1.45 at 0 / reference / 2x reference rpm
  (reference 240 rpm diesel, 150 rpm electric); volume 90 / 98 / 100 % (silent below 4 rpm).
  In the interior * 0.86; outside above water * 0.97..1 (falling with depth) and silent once the
  hull is fully under water. The propeller follows the same pitch/volume.
* **Wake**: `1 - 0.61 * (depth - 2) / 4`, off below 0.4. **Wave lapping** while nearly stopped
  (< 5 rpm) and shallower than 7 m: `100 - 5 * depth` percent (off below 70).
* **Rain on deck** above water while it rains.
* **Hull creaks** (interior, player only): depth bands 10 / 100 / 150 / 200 m pick the creak
  strength; creaks come at random 5..15 s at first, later `14..24 s + a growing delay`
  (the delay grows by dt/10 up to 20 s while deep); a random step of one band up or down.
* **Events** (messages): torpedo tube door, diving, surfacing, engine switch, the dive sequence
  with a 10-s siren, blowing and flooding the tanks.
* An "own boat" hydrophone target is put on the electric-engine sound's object.

### Other ships: "ShipSound" (SdShipCtl.cpp)

* Engine pitch 0.66 / 1.0 / 1.45 and volume 94 / 98 / 100 % at 0 / reference / 2x reference rpm,
  reference = `StdByMaxRpm` (0.5) * the engine's maximum; propeller pitch
  `0.66 + 0.84 * (rpm - 12) / 36` (0.66..1.5; rpm / 10 for engines with a reference >= 100 rpm).
* **Level of detail**: closer than `LodDistance` (30) to the camera receiver the engine,
  propeller and wake sounds play; beyond it a single "mix" loop replaces them.
* **Sinking** once the ship's origin is 0.5 below the surface: a sink loop starts (its 3D range
  set from the ship's size: min = 4 x geometry radius, max = 10 x min) and every other sound
  stops for good; the hydrophone hears a separate sinking sound, 60..100 % by depth.
* Each ship carries two hydrophone targets (engine and propeller) fed with the same pitch and
  volume.

### Aircraft: "AirplaneSound" (SdAirplane.cpp)

Engine pitch 0.66 / 1.0 / 1.3 and volume 94 / 98 / 100 % (reference = 0.5 x the engine
maximum); after the damage controller has run, a damaged-engine loop replaces the engine; in the
water everything stops. A siren plays for 10 s on message 0x177C9549 *(the sender is outside
these plugins; presumably the dive attack)*. Heard from the interior the volume falls with the
player's depth: `* (15 - depth, clamped 5..15) * 0.088`; nothing under water outside or on the
hydrophone.

### Sonar pings: "SonarSound" (SdDetect.cpp)

Ships whose sonar sensor is of type 3 *(active sonar, by inference)* ping the player when the
player's unit is that sensor's target and within its range. Only the most relevant pinger is
heard (active ones first, then the nearest), only in the interior or on the hydrophone. The ping
interval is the echo round trip plus 1 s: `dist * 2 / 1482 + 1` seconds (+2 s for the non-active
case; 1482 m/s is the speed of sound in water). Volume `100 - 21 * dist / range` percent
(randomly 88..94 % of that when not active), +3 on the hydrophone.

### The hydrophone: "SonarCtl" and "SonarTarget" (SonarCtl.cpp)

The player's hydrophone works only in environment 4. It listens along a 10-degree beam on a
bearing the player turns (degrees relative to the boat), up to 4000 units:

* targets within 10 units are heard all round, 97 % falling to 70 % at 10 units;
* targets in the beam: `(100 - 40 * dist / range) * (0.7 + 0.3 * centring)` percent; closer than
  100 units the beam is widened by the target sound's size;
* each target's sound gets `gain * target level * volume / 100`; the gain is set when the game
  switches the hydrophone on (SHSound message 0x6E). The target level is the engine volume
  that the ship/submarine controller writes.

A "SonarTarget" plays its sound (by identifier, default "hyd") only while the hydrophone hears
it: looping sounds start and stop with it, one-shots play once.

### Other controllers

* **"SplashWave"** (SdSplashWave.cpp): each bow splash restarts its sound at
  `80 + 20 * strength` percent, fading to 60 % of that over the last 2 s; * 0.8 with the camera
  under water, silent in the interior and on the hydrophone.
* **"SoundProxyStop"** (SdProxyStop.cpp): avoids stacking identical effects: when it starts, if
  another proxy of the same `Category` number registered in the last 0.2 s is within 1.5 world
  units, it stops its own sound.
* **"Speech"** (SdSpeechCtl.cpp): plays `<voice folder><name>.ogg` (the voice folder comes from
  Utils) on two alternating sources, as library sound "Speech.Voice" in category SPEECH,
  positioned at the speaker only in the interior environment.
* **"MenuSound"** (SdMenu.cpp): 35 interface sounds by index (menu music, clicks, periscope,
  TDC dials). The menu music (index 0) is category MUSIC; the others FXMAIN.

## Messages

Sound sources (Sound.act `SoundSourceCtl::Message`), floats passed by pointer:

| msg | effect |
|---|---|
| -1 / -2 | create from a wave file / leave the source list |
| 1 | play (p1) or stop, p2 = loop |
| 7 | the same, applied at once |
| 2 | controller volume (percent) |
| 3 | pitch factor |
| 4 | min / max distance |
| 5 | resume |
| 6 | volume dip of 3 points, ramped back over 30 updates |
| 8 | re-read the category volume |
| 0x65 / 0x67 | the "Volume" property / the fade factor |

SHSound (sent by sh3.exe): -1 refresh all, 0 draw statistics, 1 stop all and free music, 2 the game
ini, 3 music + sounds message 6, 4 create the interface sounds, 10/11 set/get a category volume,
12 save the volume options, 100 dive sequence, 0x65/0x6D/0x6E hydrophone toggle/off/on, 0x66,
0x68..0x6B gramophone and music switching, 0x67 blur, 0x6C get the interface sounds.

MenuSound: 1000 play/stop by index, 0xB24B5D19 index by name, 0xF2024D29 menu music on/off,
1001 refresh volumes.

## Source files

| file | contents |
|---|---|
| Sound/Sound.cpp | DirectSound device, `CSListener`, `CSSource` |
| Sound/SoundFile.cpp, SoundFile.h, Mp3Stream.cpp | file readers, `MemoryFileCache` |
| Sound/SSource.cpp, SSource.h | `SoundInfo`, the sound library, "SoundSource" |
| Sound/SoundMgr.cpp, SoundMgr.h | categories, volumes, statistics |
| Sound/SoundList.cpp, SoundList.h | global pause list |
| Sound/SMicrophone.cpp, SMicrophone.h | "Receiver" |
| Sound/Playlist.cpp, Playlist.h, SdPlaylist.cpp, SdPlaylist.h | the two playlists |
| SH3Sound/SHSound.cpp | root controller, options, listeners, blur |
| SH3Sound/SdAmbient.cpp, SdAlgo.cpp | environment, ambience, wind gusts, AmbientVolume |
| SH3Sound/SdMusic.cpp | music states, gramophone |
| SH3Sound/SdSubCtl.cpp, SdShipCtl.cpp, SdAirplane.cpp, SdSplashWave.cpp | vehicle sounds |
| SH3Sound/SdDetect.cpp, SonarCtl.cpp | sonar pings, hydrophone |
| SH3Sound/SdSpeechCtl.cpp, SdMenu.cpp, SdProxyStop.cpp | speech, interface, proxy stop |
| SH3Sound/SdCommon.h | Sound.act interfaces as seen from SH3Sound, shared globals |
