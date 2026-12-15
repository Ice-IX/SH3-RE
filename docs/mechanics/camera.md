# Cameras (CameraManager.act, CameraBehavior.act, EventCamera.act)

The game's views (command room, periscope, bridge, free camera, external views, event
cameras...) are built from three plugins:

* **CameraManager.act** owns one *behaviour object* per camera type and moves the scene camera
  with the active one. Source: `src/silenthunter_root/silenthunter3/src/camera/`
  (`CameraManager.cpp`, `GameCameras.cpp`).
* **CameraBehavior.act** holds the controllers that make up a behaviour object: free move,
  rotation, zoom, projection, pendulums, paths and so on. Source:
  `src/silenthunter_root/silenthunter3/src/camera/CameraBehavior/`.
* **EventCamera.act** provides the cinematic "event camera" for torpedo launches, impacts,
  sinkings and the like. Source: `src/silenthunter_root/silenthunter3/src/EventCamera/`.

Build and matching notes: `re/archive/docs/cameramanager.md`, `re/archive/docs/camerabehavior.md`,
`re/archive/docs/eventcamera.md`.

## Camera types and the manager

There is one manager, `CCameraManager::g_pCameraManager`, a render controller on the scene
camera. sh3.exe creates it with `sRuntimeClass::Create("CameraManager", list, root, library)`.
`library` is the loaded camera library, presumably `cameras.dat`: the code's own error text says
"Camera not found or not loaded from cameras.dat!".

**Camera types.** The library's children carry a `CamUserData` sub-object whose "Camera"
property is the camera type, an index from 0 to 27:

| Index | Type | Index | Type | Index | Type | Index | Type |
|---|---|---|---|---|---|---|---|
| 0 | CommandRoomFree | 7 | DeckGun | 14 | ObjectView | 21 | HelmsmanView |
| 1 | Free | 8 | RadioSonarRoom | 15 | ConningTower | 22 | HydrophoneView |
| 2 | Periscope | 9 | FlakGun | 16 | ConningPeriscope | 23 | RadioView |
| 3 | InteriorFore | 10 | A01Gun | 17 | DeckGunZoom | 24 | CaptainsBed |
| 4 | InteriorAft | 11 | A02Gun | 18 | UZO | 25 | WatchView |
| 5 | ConningDeck | 12 | NavigatorView | 19 | RadioRoomFree | 26 | Museum |
| 6 | Binocular | 13 | WeaponsOffView | 20 | ConningTowerFree | 27 | ObsPeriscope |

-1 means none. The manager clones each tagged object once and logs duplicates and missing
types.

**Activating a camera.** Message `0xCE48E005` carries `{type, target, keepPosition}`:
* The behaviour object is re-parented to `target`, or to the scene root, where it starts at the
  scene camera's present position.
* Its controllers (category 1006) are reset.
* The manager broadcasts `0xCE48E005` (p1 = keepPosition, p2 = target) to the behaviour's
  hierarchy, so every controller on the object can initialise itself.

**Deactivating.** `0xCE48E004` stops the behaviour's controllers and broadcasts `0xCE48E004`.
With p1 != 0 it also re-activates the previous camera.

**Each frame.** The manager:
* copies the world transform of the deepest child of the active behaviour object onto the scene
  camera;
* stores the active zoom factor (the answer to `0xCE48E01E`, normally COptical's) in a field of
  the scene root.

While two of the time-compression values are equal (reading this as "paused" is a guess), the
behaviour object itself is updated only if a controller answers `0xCE48E00D` with true. That
controller is CameraParams' "FreeMode".

### Manager messages

| Message | Meaning |
|---|---|
| `0xCE48E005` | Activate a camera. |
| `0xCE48E004` | Deactivate the camera. |
| `0xCE48E006` | Is type p1 the active one? |
| `0xCE48E008` | Behaviour object of type p1. |
| `0xCE48E009` | Active behaviour object. |
| `0xCE48E00A` | Active type. |
| `0xCE48E00B` | Previous object. |
| `0xCE48E00C` | Parent of the active behaviour. |

Any other message is broadcast to the active behaviour's controllers, and the first answer is
returned. This is how the camera commands (sh3commands `CameraCmd`) reach them. See
`docs/mechanics/commands.md`.

## Behaviour controllers (CameraBehavior.act)

The CameraBehavior headers give the property units, often as `[0.1 m]`. Where the editor text
and the code differ, this section follows the code.

Most of these controllers have a configurator twin, `<Name>Cfg` (TRuntime.h's
`TConfiguratorCtl`). It copies its own parameter set onto the n-th instance of the controller
("InstaceOccurence", 0 = all) at run time.

### Moving the camera

**FreeMove**
* Properties:
  * MoveSpeed (m/s, default 3), MoveInertia (0.05) and MoveRun (x7 in run mode);
  * RotationSpeed (deg/s, default 120), RotationInertia (0.2) and RotationRun (2);
  * InclAngle and InclInertia, which bank the camera in turns;
  * MaxAngle (pitch limit, default 90 deg) and MaxHeight.
* Input messages:
  * `E013`/`E014` forward/back, `E015`/`E016` left/right, `E017`/`E018` up/down;
  * `E019`/`E01A` yaw, `E01B`/`E01C` pitch;
  * p1 is a float amount, and p2 != 0 means run.
* Velocity and turn rate follow the input with a first-order lag:
  `v += (target - v) * min(dt / inertia, 1)`.
* Above MaxHeight the camera is pulled down.
* `0xCE48E007` jumps to a reference object.

**SphericalMove** is a FreeMove that stays between r and 2r from the centre of the target's
bounding sphere, which makes it an orbit camera.

**AxisRotation** rotates the object about one local axis ("Axe").
* RotationSpeed is in deg/s, and RotationInertia is a lag in seconds.
* An optional Radius makes the object orbit its start point.
* Angles Min/Max are in degrees. [0, 0] means no limit.
* The angle advances by speed/30 per frame, a fixed step that does not use dt.

**RestrictedRotation** is a look-around head.
* Azimuth and elevation have Min/Max limits (defaults -180..180 and -10..70 degrees).
* The response to input has a 0.1 s lag.
* With "Targetable" set, it can track a target object (`0xCE48E026`).
* "Tight" means the view's up axis follows the parent; otherwise it stays the world vertical.

**FollowPath** (exported) moves the object along a chain of `BezierWP` waypoints
(BezierWaypoint.act), starting at "Start_waypoint".
* Each waypoint has a speed and a wait time, and the speed is interpolated between waypoints.
* With "Target_waypoint" set, a hidden `CameraTarget#` object runs along a second chain and
  the camera looks at it.
* Waypoint events are sent to the object's controllers.

**FollowPathMonitor** turns those events into state-machine actions for the scripts. Their
names are configurable:
* a condition that tests the last event;
* an action that freezes the path ("On"/off);
* an action, "GoNow", that ends the current wait.

See `docs/mechanics/statemachine.md`.

**CameraPositioner.** On activation it copies chosen axes of the world position and rotation
from a sub-object of the *previous* camera, found by name in "VirtualCameras", so that a camera
switch keeps the viewpoint.

**SubFolow** puts the object at the player's submarine, at height "Y", when the camera is
activated.

**EditObjPos** is an editing aid. It sets the object to a fixed local position, or records the
current one.

**CommandForward** forwards all camera messages to another camera type's behaviour
("ToCamera"). While Scroll Lock is held, it stops the controllers that follow it.

### View and lens

**CameraParams** applies these settings to the scene camera while active and restores the old
values afterwards:
* "AngularAngle": the view angle in degrees, default 39;
* "ClipDistance" and "FarDistance": entered in 0.1 m units;
* "Viewport": normalised Left/Right/Top/Bottom.

It also handles these messages:
* `0xCE48E023`/`0xCE48E024`: zoom one step. The view's tan(angle/2) changes by 0.15 at 1.0 per
  second.
* `0xCE48E028`: answers "Environment" (1 interior, 2 periscope, 3 exterior).
* `0xCE48E00D`: answers "FreeMode", which means the camera keeps updating while paused.

**Optical** (exported) is the zoom of the periscope, the binoculars and the UZO.
* The field of view is the saved one divided by the zoom.
* The near clip becomes zoom x near / 2.
* Zoom is limited to [MinZoom, MaxZoom]. An optional "ZoomLevels" list gives fixed steps.
* Messages:
  * `E01F`: set the zoom;
  * `E020`/`E021`: multiply the zoom by (1 +- p1);
  * `E022`: go to the next or previous level, wrapping when p2 is set;
  * `E01E`: return the current zoom.

**CameraEffects** reacts when the camera object crosses the sea surface:
* coming up starts a "drops" effect lasting DropsDuration;
* going under starts "blur" for BlurDuration;
* inside "Radius" of the surface, the effect time is scaled by the distance.

The effect type and intensity are written into the game camera, which renders them.
CCameraGlareEffect is a test glare that you raise and lower with Q+F and Q+G.

**HideObj** hides its object while one of the camera types in "CamerasList" is active, for
example to stop boat parts from blocking an interior view.

**ReportCamera** is the intro/report camera.
* It draws a cinematic letterbox: the height left over by 16:9, at least 64 pixels.
* An escape sequence is started by a follow-path event (EscapeEventName).
* State machine names: the condition `IntroEscape` and the action `EscapeIntroNow`.
* EscapeKey, DecelTime and DecelCoef are properties, but the reconstructed code does not read
  them.

**AxisRender** is a debug aid that draws the object's X/Y/Z axes.

### Pendulums (camera sway)

**CElasticPendulum** pulls the object's Y axis towards an accumulated force F:

```
angular acceleration = Elasticity * 9.81 * (Y x F) - c * angular velocity
c = 2 * sqrt(Elasticity) * Dumper
```

* Dumper is the damping ratio; 1 means critical damping.
* Integration uses sub-steps of at most 1/30 s.
* There is no twist about Y.
* The X and Z tilt is limited to +-MaxAngle degrees.
* Defaults: Elasticity 10, Dumper 0.8, MaxAngle 180.

**CMechPendulum** takes F from up plus the motion of its mechanical controller, so the camera
sways with the boat.

**ShocksCollision** and **MechShocksPendulum** add kicks:
* collisions push away from the contact point (scaled by "Coef", at most 50 for
  ShocksCollision and 7 for MechShocksPendulum);
* explosions add strength / 1e5, at most 7;
* the interior shock controller adds its current shock.

These kicks come from the boat's collision manager.

**Spring** and **RotSpring** form a damped spring (Elasticity 20 and Friction 10 by default),
integrated with sub-steps of at most 0.03 s. RotSpring:
* turns the object's Z axis towards a point given in a target object's frame (`0xCE48E007`);
* stops the manual rotation controllers of its camera while a target is set.

## Event camera (EventCamera.act)

* The game sends event numbers 1..17 to the `EventCamera` controller. The table is in
  `EventCamera.h`: torpedo launch left/right, cruise, target, four impact quadrants, depth
  charge, ship sink, plane torpedo fire, plane sink, plane explosion, end of mission under
  water or on the surface, and depth charge launch.
* The detectors in `EvLaunch.cpp` generate most of these events. They are controllers placed on
  torpedoes, depth charges, ships and planes.
* Gameplay switch 12, `NoEventCamera` (Utils.dll, see [utils.md](utils.md#gameplay-realism-settings)),
  disables the event camera (UpdateEnabled).

**Setting up an event.**
* Each event has a waypoint object under `EventCamera_Waypoints` in the scene, with an
  `EventProps` tag. Its fields are Event, Priority, IntrSamePrio (not read by the code),
  LifeTime (seconds, default 10), WpCameraStart and WpTargetStart.
* When an event starts:
  * the two start waypoints are attached to the event's objects;
  * a FollowPath runs the event camera along the camera path while it looks along the target
    path.
* A running event is replaced only by one of higher priority. A depth-charge event that gets
  another depth charge just has its lifetime renewed.

**Ending an event.** The event ends in any of these cases:
* LifeTime runs out;
* an involved object disappears;
* the camera or target object is farther from the player than a gameplay-settings distance
  minus 2000 (units not established);
* a stop message (-97) arrives.

**Shake and blur on torpedo impact.** These are configured in `data/cfg/EventCamera.cfg`,
section `[TorpedoImpact]`:

| Key | Default | Notes |
|---|---|---|
| ShakeMagnitude | 0.03 | |
| ShakeFrequency | 30 | |
| ShakeDuration | 2 | seconds |
| BlurIntensity | 1 | clamped to 0..1 |
| BlurDuration | 2 | seconds |

* The shake is a triangle-wave rotation on each axis, with random signs and weights.
* Magnitude, frequency and duration are each randomised by +-20%.
* The amplitude decays as (1.008 - t^2).
* A torpedo passing within 0.6 units of the camera during a launch event causes a small shake.

**How sh3.exe reads the event camera.**
* `-100`: places its render camera at the event view.
* `-95`: gets the blur amount and the camera and target objects.
* `-94`: gets the event caption and the remaining time.

### Detector thresholds (world units)

| Detector | Event |
|---|---|
| EventLaunchTorpedo | Cruise (4) 3 s after launch. Target (5) within 20 units of its target. Impact quadrant 6..9 when it is destroyed within 20 units of the target. |
| EventLaunchDepthCharge | 10 when the charge is within 5.5 units of the player. |
| EventLaunchShip | 11 when the ship's origin goes below y = -0.7. |
| EventLaunchPlane | 14 when its torpedo controller has run and stopped with the plane above water. It ends that event 4 s after the plane touches the water. |
| EventLaunchBomb | 12 when the plane is within weapon range of its target and heading at it within 15 deg. |

## Open points

* The meaning of several fields is not known: the scene camera's +0xA8, the hidden flag at
  +0xB1 that HideObj sets, and the gameplay settings float at +0x9C (a range; see
  [utils.md](utils.md#gameplay-realism-settings)).
* The time-compression indices (0x12, 0, 1, 13, 18) are compared, but what the comparisons mean
  here is not identified (the cause list of the time compression manager is in
  [utils.md](utils.md#time-compression)).
* The world unit is not pinned down by this code. Properties marked `[0.1 m]` are multiplied by
  0.1, which fits the 10 m scene unit of the other modules
  ([README.md](README.md#conventions-used-throughout)).
