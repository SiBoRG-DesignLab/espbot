# isaac_sim_robot_setup.py
#
# Run ONCE per fresh import, with the timeline STOPPED: paste into Isaac Sim's
# Script Editor (Window > Script Editor) and press Run.
#
# Isaac Sim 6.2's URDF import dialog has no Joints & Drives section, so every
# imported joint arrives with Drive Stiffness 0 and Damping 0 (zero holding
# force; see the arm package's "ragdoll" saga). This script does the
# drive-wheeled-robot version of that fix, plus the other things a robot that
# drives on a floor needs:
#
#   1. Finds the Articulation Root (never hard-coded: it has taken three
#      different shapes across imports of the same model).
#   2. Wheel joints  -> VELOCITY drives (Stiffness 0, Damping > 0). The control
#                       script then sets a target speed, like a motor.
#   3. Servo joints  -> POSITION drives (Stiffness + Damping), like the arm.
#   4. Friction: grippy material on the wheels, slippery one on the caster.
#      Without this every link gets PhysX's default friction and a skid
#      caster drags the robot round in circles. (Mecanum: the wheels get a
#      zero-friction material instead, because the mecanum control script
#      moves the chassis itself; see the README.)
#   5. Adds a ground plane and a Physics Scene if the stage has none.
#   6. Lifts the robot so its lowest point sits just above the ground, so it
#      doesn't start half-buried (Fusion's origin is rarely at the wheel bottoms).
#
# Everything here is ordinary USD, saved with the stage and kept through
# Stop/Play. Re-running it is harmless.
#
# Set ROBOT_KIND, then fill in the names below to match YOUR model. The
# defaults match sample_diwheel.urdf / sample_mecanum.urdf. Names must match the Stage tree exactly. A Fusion joint
# name with a space in it arrives USD-mangled (e.g. "tn__leftwheel_n9"), so name
# joints without spaces in Fusion.

import math

import omni.timeline
import omni.usd
from pxr import Gf, Sdf, Usd, UsdGeom, UsdPhysics, UsdShade

# ---------------- Your model ----------------
ROBOT_KIND = "diwheel"     # "diwheel" or "mecanum"

# "" = find the Articulation Root automatically (recommended).
ROBOT_PRIM_PATH = ""

if ROBOT_KIND == "diwheel":
    WHEEL_JOINTS    = ["left_wheel_joint", "right_wheel_joint"]
    SERVO_JOINTS    = ["servo1_joint"]   # [] if your model has no servo arms
    WHEEL_LINKS  = ["left_wheel", "right_wheel"]   # get the grippy material
    CASTER_LINKS = ["caster"]                       # get the slippery material ([] if none)
else:
    WHEEL_JOINTS    = ["fl_wheel_joint", "fr_wheel_joint", "rl_wheel_joint", "rr_wheel_joint"]
    SERVO_JOINTS    = ["servo1_joint", "servo2_joint"]
    WHEEL_LINKS  = ["fl_wheel", "fr_wheel", "rl_wheel", "rr_wheel"]   # get the zero-friction material
    CASTER_LINKS = []
assert ROBOT_KIND in ("diwheel", "mecanum"), 'ROBOT_KIND must be "diwheel" or "mecanum"'

# ---------------- Drives ----------------
# Wheel velocity drive. Torque = damping x (target speed - actual speed).
# Start here; raise if the wheels can't reach speed, lower if they chatter.
WHEEL_DAMPING = 1000.0
# Optional torque limit per wheel, emulating the motor's stall torque.
# None = leave whatever the importer set. Estimate for the TT 1:90 metal
# gearbox at 6 V: roughly 0.1-0.2 N*m (check the datasheet for your motor).
WHEEL_MAX_TORQUE = None

# Servo position drives: the arm package's confirmed starting point.
SERVO_STIFFNESS = 10000.0
SERVO_DAMPING   = 500.0

# ---------------- Friction ----------------
WHEEL_STATIC_FRICTION,  WHEEL_DYNAMIC_FRICTION  = 1.0, 0.9    # rubber-ish
CASTER_STATIC_FRICTION, CASTER_DYNAMIC_FRICTION = 0.02, 0.02  # ball caster / smooth skid
MATERIALS_PATH = "/World/PhysicsMaterials"

# ---------------- Ground / placement ----------------
CREATE_GROUND   = True
GROUND_PATH     = "/World/GroundPlane"
LIFT_TO_GROUND  = True
GROUND_CLEARANCE_M = 0.002    # robot starts 2 mm up and drops onto its wheels


def select_physx_variants(stage):
    """Isaac Sim 6.2's importer puts all physics (rigid bodies, joints, the
    Articulation Root) inside a "Physics" variant set (mujoco / none / physics
    / physx) and can leave NO variant selected: the robot is then only shapes
    and 0 Articulation Roots are found. Select "physx" where nothing is chosen."""
    for prim in stage.GetPseudoRoot().GetChildren():
        candidates = [prim] + list(prim.GetChildren())   # robot at top level or under /World
        for p in candidates:
            vsets = p.GetVariantSets()
            if "Physics" not in vsets.GetNames():
                continue
            vs = vsets.GetVariantSet("Physics")
            current = vs.GetVariantSelection()
            names = vs.GetVariantNames()
            if current in ("", "none") and "physx" in names:
                vs.SetVariantSelection("physx")
                print(f"{p.GetPath()}: Physics variant was '{current}', set to 'physx' "
                      f"(the import had no physics switched on)")
            elif current not in ("physx",):
                print(f"{p.GetPath()}: Physics variant is '{current}' (choices {list(names)}). "
                      f"If the robot doesn't move, set it to 'physx'.")


def find_articulation_roots(stage):
    return [p for p in stage.Traverse() if p.HasAPI(UsdPhysics.ArticulationRootAPI)]


def robot_top_prim(stage, prim):
    """The robot's own top-level prim: the ancestor just below the pseudo-root,
    or just below /World if the robot was imported under /World."""
    while True:
        parent = prim.GetParent()
        if not parent or parent.IsPseudoRoot() or parent.GetPath() == Sdf.Path("/World"):
            return prim
        prim = parent


def prims_named(root, names):
    """name -> list of prims under root (instance proxies included)."""
    found = {n: [] for n in names}
    for p in Usd.PrimRange(root, Usd.TraverseInstanceProxies()):
        if p.GetName() in found:
            found[p.GetName()].append(p)
    return found


def set_drive(prim, kind, stiffness, damping, max_force=None):
    drive = UsdPhysics.DriveAPI.Get(prim, kind)
    if not drive:
        drive = UsdPhysics.DriveAPI.Apply(prim, kind)
    drive.CreateStiffnessAttr().Set(float(stiffness))
    drive.CreateDampingAttr().Set(float(damping))
    drive.CreateTargetPositionAttr().Set(0.0)
    drive.CreateTargetVelocityAttr().Set(0.0)
    if max_force is not None:
        drive.CreateMaxForceAttr().Set(float(max_force))


def make_material(stage, name, static_f, dynamic_f, combine):
    path = f"{MATERIALS_PATH}/{name}"
    mat = UsdShade.Material.Define(stage, path)
    api = UsdPhysics.MaterialAPI.Apply(mat.GetPrim())
    api.CreateStaticFrictionAttr().Set(static_f)
    api.CreateDynamicFrictionAttr().Set(dynamic_f)
    api.CreateRestitutionAttr().Set(0.0)
    # "min" lets the caster stay slippery on any floor; "max" lets the wheels
    # keep their grip. Without this, PhysX averages the two surfaces.
    try:
        from pxr import PhysxSchema
        px = PhysxSchema.PhysxMaterialAPI.Apply(mat.GetPrim())
        px.CreateFrictionCombineModeAttr().Set(combine)
    except Exception as e:
        print(f"  (couldn't set friction combine mode on {name}: {e}; the average is used instead)")
    return mat


def bind_physics_material(link_prim, mat):
    """Bind to every collider under the link. Colliders inside an instance
    (instance proxies) can't be edited, so for those the link itself gets the
    binding and the collider inherits it."""
    bound = 0
    bind_link = False
    for p in Usd.PrimRange(link_prim, Usd.TraverseInstanceProxies()):
        if p.HasAPI(UsdPhysics.CollisionAPI):
            if p.IsInstanceProxy():
                bind_link = True
            else:
                UsdShade.MaterialBindingAPI.Apply(p).Bind(
                    mat, UsdShade.Tokens.weakerThanDescendants, "physics")
                bound += 1
    if bind_link or bound == 0:
        UsdShade.MaterialBindingAPI.Apply(link_prim).Bind(
            mat, UsdShade.Tokens.weakerThanDescendants, "physics")
    return bound, bind_link


def ensure_physics_scene(stage):
    for p in stage.Traverse():
        if p.IsA(UsdPhysics.Scene):
            return
    scene = UsdPhysics.Scene.Define(stage, "/World/PhysicsScene")
    scene.CreateGravityDirectionAttr().Set(Gf.Vec3f(0.0, 0.0, -1.0))
    scene.CreateGravityMagnitudeAttr().Set(9.81)
    print("Added a Physics Scene at /World/PhysicsScene")


def ensure_ground(stage):
    if stage.GetPrimAtPath(GROUND_PATH):
        print(f"Ground plane already at {GROUND_PATH}")
        return
    try:
        from omni.physx.scripts import physicsUtils
        physicsUtils.add_ground_plane(stage, GROUND_PATH, "Z", 10.0,
                                      Gf.Vec3f(0.0, 0.0, 0.0), Gf.Vec3f(0.5))
        print(f"Added a ground plane at {GROUND_PATH}")
    except Exception as e:
        print(f"Couldn't add a ground plane automatically ({e}). "
              f"Add one by hand: Create > Physics > Ground Plane.")


def lift_to_ground(stage, top):
    cache = UsdGeom.BBoxCache(Usd.TimeCode.Default(),
                              [UsdGeom.Tokens.default_, UsdGeom.Tokens.render])
    rng = cache.ComputeWorldBound(top).ComputeAlignedRange()
    if rng.IsEmpty():
        print("Couldn't measure the robot's size; not lifting it.")
        return
    lowest = rng.GetMin()[2]
    dz = GROUND_CLEARANCE_M - lowest
    if abs(dz) < 1e-4:
        print("Robot already sits on the ground.")
        return
    xf = UsdGeom.Xformable(top)
    op = next((o for o in xf.GetOrderedXformOps()
               if o.GetOpType() == UsdGeom.XformOp.TypeTranslate), None)
    if op is None:
        op = xf.AddTranslateOp()
    current = op.Get()
    if current is None:
        current = Gf.Vec3d(0.0, 0.0, 0.0)
    # Keep the op's own precision (Vec3d or Vec3f)
    op.Set(type(current)(current[0], current[1], current[2] + dz))
    size = rng.GetSize()
    print(f"Moved {top.GetPath()} by {dz * 1000:+.1f} mm in Z so its lowest point is "
          f"{GROUND_CLEARANCE_M * 1000:.0f} mm above the ground. "
          f"Robot size: {size[0] * 1000:.0f} x {size[1] * 1000:.0f} x {size[2] * 1000:.0f} mm "
          f"(if that's ~1000x off, see the README's units note).")


def main():
    if omni.timeline.get_timeline_interface().is_playing():
        print("Press Stop first, then run this script again (drives and positions "
              "should be set while the simulation is stopped).")
        return

    stage = omni.usd.get_context().get_stage()

    if UsdGeom.GetStageUpAxis(stage) != UsdGeom.Tokens.z:
        print("WARNING: this stage is not Z-up. The ground plane and lift assume Z-up.")

    # 0. Physics variant (6.2 importer can leave it unselected)
    select_physx_variants(stage)

    # 1. Articulation Root
    if ROBOT_PRIM_PATH:
        root = stage.GetPrimAtPath(ROBOT_PRIM_PATH)
        if not root:
            print(f"No prim at ROBOT_PRIM_PATH = {ROBOT_PRIM_PATH}")
            return
    else:
        roots = find_articulation_roots(stage)
        if len(roots) != 1:
            print(f"Found {len(roots)} Articulation Roots: {[str(r.GetPath()) for r in roots]}. "
                  f"Set ROBOT_PRIM_PATH to the robot's one by hand.")
            return
        root = roots[0]
    top = robot_top_prim(stage, root)
    print(f"Articulation Root: {root.GetPath()}   (robot top prim: {top.GetPath()})")
    print("  -> use this path for ROBOT_PRIM_PATH in the control script, or leave it \"\" there too.")

    # List every movable joint, so names are easy to copy
    joints = [p for p in Usd.PrimRange(top, Usd.TraverseInstanceProxies())
              if p.IsA(UsdPhysics.RevoluteJoint) or p.IsA(UsdPhysics.PrismaticJoint)]
    print("Movable joints in this robot:",
          [f"{j.GetName()} ({'prismatic' if j.IsA(UsdPhysics.PrismaticJoint) else 'revolute'})"
           for j in joints])

    # 2-3. Drives
    found = prims_named(top, WHEEL_JOINTS + SERVO_JOINTS)
    problems = 0
    for name in WHEEL_JOINTS + SERVO_JOINTS:
        if len(found[name]) != 1:
            print(f"  !! joint '{name}': found {len(found[name])} prims with that name "
                  f"(need exactly 1). Check the name against the list above.")
            problems += 1
            continue
        prim = found[name][0]
        if name in SERVO_JOINTS:
            set_drive(prim, "angular", SERVO_STIFFNESS, SERVO_DAMPING)
            print(f"  servo    {name}: position drive stiffness {SERVO_STIFFNESS}, damping {SERVO_DAMPING}")
        else:
            set_drive(prim, "angular", 0.0, WHEEL_DAMPING, WHEEL_MAX_TORQUE)
            lim = "" if WHEEL_MAX_TORQUE is None else f", max torque {WHEEL_MAX_TORQUE}"
            print(f"  wheel    {name}: velocity drive (stiffness 0, damping {WHEEL_DAMPING}{lim})")
            lim_attr = prim.GetAttribute("physics:lowerLimit")
            lim = lim_attr.Get() if lim_attr and lim_attr.HasAuthoredValue() else None
            if lim is not None and math.isfinite(lim) and lim > -1e6:
                print(f"     note: {name} has joint limits. Wheels must spin freely: in Fusion, "
                      f"turn the revolute joint's limits off so it exports as 'continuous'.")

    # 4. Friction
    links = prims_named(top, WHEEL_LINKS + CASTER_LINKS)
    if ROBOT_KIND == "mecanum":
        # The chassis is moved by the control script; wheels that grip would fight it
        grip = make_material(stage, "MecanumWheelSlip", 0.0, 0.0, "min")
    else:
        grip = make_material(stage, "WheelGrip", WHEEL_STATIC_FRICTION, WHEEL_DYNAMIC_FRICTION, "max")
    slick = make_material(stage, "CasterSlick", CASTER_STATIC_FRICTION, CASTER_DYNAMIC_FRICTION, "min")
    for name in WHEEL_LINKS + CASTER_LINKS:
        if not links[name]:
            print(f"  !! link '{name}' not found; no friction material bound to it.")
            problems += 1
            continue
        mat = grip if name in WHEEL_LINKS else slick
        n, via_link = bind_physics_material(links[name][0], mat)
        how = f"{n} collider(s)" + (" + the link (instanced colliders)" if via_link else "")
        print(f"  friction {name}: {mat.GetPath().name} bound to {how}")

    # 5-6. Scene, ground, placement
    ensure_physics_scene(stage)
    if CREATE_GROUND:
        ensure_ground(stage)
    if LIFT_TO_GROUND:
        lift_to_ground(stage, top)

    print("Setup done." if problems == 0 else
          f"Setup finished with {problems} problem(s) above. Fix the names and run it again.")
    print("Next: press Play. The robot should drop onto its wheels and sit still.")


main()
